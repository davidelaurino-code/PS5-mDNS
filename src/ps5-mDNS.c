/*
 * PS5 mDNS Responder
 * Copyright (C) 2026 Davide Laurino
 *
 * This file is part of PS5 mDNS Responder.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Publishes one fixed mDNS host record:
 *   ps5.local. -> the PS5's active LAN IPv4 address
 *
 * This is an mDNS responder only. It does NOT listen on DNS port 53,
 * change DNS settings, or forward DNS queries.
 */
#define _DEFAULT_SOURCE 1

/* Project settings */
#define PROJECT_VERSION "0.1.0b"
#define MDNS_HOSTNAME   "ps5"
#define MDNS_FQDN       MDNS_HOSTNAME ".local"

#include <arpa/inet.h>
#include <errno.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <stdarg.h>
#include <sys/syscall.h>

#define MDNS_GROUP       "224.0.0.251"
#define MDNS_PORT        5353
#define MDNS_TTL         120U
#define PACKET_MAX       1500
static const char g_name[] = MDNS_FQDN;

/* PS5 on-screen notification API (same request layout used by PS5 payloads). */
#ifdef SYS_thr_set_name
typedef struct notify_request {
    char reserved[45];
    char message[3075];
} notify_request_t;

extern int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);

static void
notify(const char *fmt, ...)
{
    notify_request_t request;
    va_list args;

    memset(&request, 0, sizeof(request));
    va_start(args, fmt);
    vsnprintf(request.message, sizeof(request.message), fmt, args);
    va_end(args);

    (void)sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
}
#else
/* Keep the optional native Linux compile check independent of PS5 APIs. */
static void
notify(const char *fmt, ...)
{
    (void)fmt;
}
#endif

static volatile sig_atomic_t g_stop = 0;

static uint16_t
get_u16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static void
put_u16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)(value & 0xff);
}

static void
put_u32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

static void
on_signal(int sig)
{
    (void)sig;
    g_stop = 1;
}

/*
 * Select an active LAN IPv4 address. Prefer RFC1918 private addresses,
 * then fall back to any non-loopback, non-link-local IPv4 address.
 */
static int
find_lan_ipv4(struct in_addr *result)
{
    struct ifaddrs *ifas = NULL;
    struct in_addr private_addr = {0};
    struct in_addr fallback = {0};
    int have_private = 0;
    int have_fallback = 0;

    if (getifaddrs(&ifas) != 0) {
        perror("getifaddrs");
        return -1;
    }

    for (struct ifaddrs *it = ifas; it; it = it->ifa_next) {
        struct sockaddr_in *sin;
        uint32_t host;

        if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET)
            continue;
        if (!(it->ifa_flags & IFF_UP) || (it->ifa_flags & IFF_LOOPBACK))
            continue;

        sin = (struct sockaddr_in *)it->ifa_addr;
        host = ntohl(sin->sin_addr.s_addr);
        if (host == INADDR_ANY || (host >> 16) == 0xA9FE)
            continue; /* unspecified or link-local 169.254/16 */

        if (!have_fallback) {
            fallback = sin->sin_addr;
            have_fallback = 1;
        }

        if (!have_private &&
            (((host & 0xff000000U) == 0x0a000000U) ||
             ((host & 0xfff00000U) == 0xac100000U) ||
             ((host & 0xffff0000U) == 0xc0a80000U))) {
            private_addr = sin->sin_addr;
            have_private = 1;
        }
    }

    freeifaddrs(ifas);

    if (have_private)
        *result = private_addr;
    else if (have_fallback)
        *result = fallback;
    else
        return -1;

    return 0;
}

/* Decode a DNS name, including compression pointers, into lower-case text. */
static int
read_dns_name(const uint8_t *packet, size_t packet_len,
              size_t *offset, char *out, size_t out_len)
{
    size_t pos = *offset;
    size_t resume = 0;
    size_t out_pos = 0;
    unsigned int hops = 0;
    int jumped = 0;

    if (pos >= packet_len || out_len < 2)
        return -1;

    for (;;) {
        uint8_t label_len;

        if (pos >= packet_len || ++hops > 128)
            return -1;

        label_len = packet[pos];
        if ((label_len & 0xc0U) == 0xc0U) {
            size_t target;
            if (pos + 1 >= packet_len)
                return -1;
            target = (size_t)(((label_len & 0x3fU) << 8) | packet[pos + 1]);
            if (target >= packet_len)
                return -1;
            if (!jumped) {
                resume = pos + 2;
                jumped = 1;
            }
            pos = target;
            continue;
        }

        if (label_len & 0xc0U)
            return -1;

        pos++;
        if (label_len == 0) {
            if (!jumped)
                resume = pos;
            break;
        }
        if ((size_t)label_len > packet_len - pos)
            return -1;
        if (out_pos + (size_t)label_len + 1 >= out_len)
            return -1;

        for (uint8_t i = 0; i < label_len; i++) {
            unsigned char c = packet[pos + i];
            out[out_pos++] = (char)((c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c);
        }
        out[out_pos++] = '.';
        pos += label_len;
    }

    if (out_pos == 0 || out_pos >= out_len)
        return -1;

    out[out_pos - 1] = '\0';
    *offset = resume;
    return 0;
}

static int
write_dns_name(uint8_t *packet, size_t packet_cap, size_t *offset,
               const char *name)
{
    const char *label = name;
    const char *dot;

    while (*label) {
        size_t len;
        dot = strchr(label, '.');
        len = dot ? (size_t)(dot - label) : strlen(label);
        if (len == 0 || len > 63 || *offset + 1 + len >= packet_cap)
            return -1;
        packet[(*offset)++] = (uint8_t)len;
        memcpy(packet + *offset, label, len);
        *offset += len;
        if (!dot)
            break;
        label = dot + 1;
    }

    if (*offset >= packet_cap)
        return -1;
    packet[(*offset)++] = 0;
    return 0;
}

static int
name_index(const char *name)
{
    return strcasecmp(name, g_name) == 0 ? 0 : -1;
}

static int
append_a_record(uint8_t *packet, size_t packet_cap, size_t *offset,
                const char *name, struct in_addr address, uint32_t ttl)
{
    if (write_dns_name(packet, packet_cap, offset, name) != 0)
        return -1;
    if (*offset + 10 + 4 > packet_cap)
        return -1;

    put_u16(packet + *offset, 1);       /* TYPE=A */
    *offset += 2;
    put_u16(packet + *offset, 0x8001);  /* IN | cache-flush */
    *offset += 2;
    put_u32(packet + *offset, ttl);
    *offset += 4;
    put_u16(packet + *offset, 4);       /* RDLENGTH */
    *offset += 2;
    memcpy(packet + *offset, &address.s_addr, 4);
    *offset += 4;
    return 0;
}

static int
send_announcement(int sock, struct in_addr local_ip, uint32_t ttl)
{
    uint8_t packet[PACKET_MAX];
    struct sockaddr_in dest;
    size_t off = 12;

    memset(packet, 0, sizeof(packet));
    put_u16(packet + 2, 0x8400); /* response + authoritative */
    put_u16(packet + 6, 1);

    if (append_a_record(packet, sizeof(packet), &off,
                        g_name, local_ip, ttl) != 0)
        return -1;

    memset(&dest, 0, sizeof(dest));
    dest.sin_family = AF_INET;
    dest.sin_port = htons(MDNS_PORT);
    if (inet_aton(MDNS_GROUP, &dest.sin_addr) == 0)
        return -1;

    if (sendto(sock, packet, off, 0,
               (struct sockaddr *)&dest, sizeof(dest)) < 0) {
        perror("sendto announcement");
        return -1;
    }
    return 0;
}

static int
answer_query(int sock, const uint8_t *query, size_t query_len,
             const struct sockaddr_in *source, struct in_addr local_ip)
{
    uint8_t response[PACKET_MAX];
    size_t qoff = 12;
    size_t roff = 12;
    uint16_t flags;
    uint16_t qdcount;
    uint16_t answers = 0;
    unsigned int answered_mask = 0;
    int use_unicast = (ntohs(source->sin_port) != MDNS_PORT);
    struct sockaddr_in dest;

    if (query_len < 12)
        return 0;
    flags = get_u16(query + 2);
    if (flags & 0x8000U) /* ignore responses, including our own announcements */
        return 0;

    qdcount = get_u16(query + 4);
    if (qdcount == 0 || qdcount > 32)
        return 0;

    for (uint16_t q = 0; q < qdcount; q++) {
        char qname[256];
        uint16_t qtype;
        uint16_t qclass;
        int idx;

        if (read_dns_name(query, query_len, &qoff, qname, sizeof(qname)) != 0)
            return 0;
        if (qoff + 4 > query_len)
            return 0;

        qtype = get_u16(query + qoff);
        qclass = get_u16(query + qoff + 2);
        qoff += 4;

        if (qclass & 0x8000U)
            use_unicast = 1; /* QU: unicast-response requested */
        if ((qclass & 0x7fffU) != 1)
            continue; /* only class IN */
        if (qtype != 1 && qtype != 255)
            continue; /* A or ANY; AAAA is intentionally not fabricated */

        idx = name_index(qname);
        if (idx < 0 || (answered_mask & (1U << idx)))
            continue;

        if (append_a_record(response, sizeof(response), &roff,
                            g_name, local_ip, MDNS_TTL) != 0)
            return 0;
        answered_mask |= (1U << idx);
        answers++;
    }

    if (answers == 0)
        return 0;

    memset(response, 0, 12);
    put_u16(response + 2, 0x8400); /* QR=1, AA=1 */
    put_u16(response + 6, answers);

    memset(&dest, 0, sizeof(dest));
    dest.sin_family = AF_INET;
    if (use_unicast) {
        dest.sin_addr = source->sin_addr;
        dest.sin_port = source->sin_port;
    } else {
        if (inet_aton(MDNS_GROUP, &dest.sin_addr) == 0)
            return 0;
        dest.sin_port = htons(MDNS_PORT);
    }

    if (sendto(sock, response, roff, 0,
               (struct sockaddr *)&dest, sizeof(dest)) < 0) {
        perror("sendto response");
        return -1;
    }

    printf("Answered mDNS query (%u record%s)\n",
           answers, answers == 1 ? "" : "s");
    return 1;
}

int
main(void)
{
    int sock = -1;
    int one = 1;
    unsigned char multicast_ttl = 255;
    unsigned char multicast_loop = 1;
    struct in_addr local_ip;
    struct ip_mreq membership;
    struct sockaddr_in bind_addr;
    struct timeval timeout;
    struct timespec pause_time = {0, 250000000L};
    char ip_text[INET_ADDRSTRLEN];
    time_t next_announce;

#ifdef SYS_thr_set_name
    (void)syscall(SYS_thr_set_name, -1, "ps5-mDNS.elf");
#endif

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    if (find_lan_ipv4(&local_ip) != 0) {
        fprintf(stderr, "No active LAN IPv4 interface found.\n");
        return 1;
    }
    if (!inet_ntop(AF_INET, &local_ip, ip_text, sizeof(ip_text))) {
        perror("inet_ntop");
        return 1;
    }

    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        perror("socket");
        return 1;
    }

    if (setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one)) < 0)
        perror("setsockopt SO_REUSEADDR");
#ifdef SO_REUSEPORT
    if (setsockopt(sock, SOL_SOCKET, SO_REUSEPORT, &one, sizeof(one)) < 0)
        perror("setsockopt SO_REUSEPORT");
#endif

    memset(&bind_addr, 0, sizeof(bind_addr));
    bind_addr.sin_family = AF_INET;
    bind_addr.sin_port = htons(MDNS_PORT);
    bind_addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sock, (struct sockaddr *)&bind_addr, sizeof(bind_addr)) < 0) {
        perror("bind UDP/5353 (another mDNS responder may own the port)");
        close(sock);
        return 1;
    }

    memset(&membership, 0, sizeof(membership));
    if (inet_aton(MDNS_GROUP, &membership.imr_multiaddr) == 0) {
        fprintf(stderr, "Invalid mDNS multicast address.\n");
        close(sock);
        return 1;
    }
    membership.imr_interface = local_ip;

    if (setsockopt(sock, IPPROTO_IP, IP_ADD_MEMBERSHIP,
                   &membership, sizeof(membership)) < 0) {
        perror("setsockopt IP_ADD_MEMBERSHIP");
        close(sock);
        return 1;
    }
    if (setsockopt(sock, IPPROTO_IP, IP_MULTICAST_IF,
                   &local_ip, sizeof(local_ip)) < 0)
        perror("setsockopt IP_MULTICAST_IF");
    if (setsockopt(sock, IPPROTO_IP, IP_MULTICAST_TTL,
                   &multicast_ttl, sizeof(multicast_ttl)) < 0)
        perror("setsockopt IP_MULTICAST_TTL");
    if (setsockopt(sock, IPPROTO_IP, IP_MULTICAST_LOOP,
                   &multicast_loop, sizeof(multicast_loop)) < 0)
        perror("setsockopt IP_MULTICAST_LOOP");

    timeout.tv_sec = 1;
    timeout.tv_usec = 0;
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                   &timeout, sizeof(timeout)) < 0)
        perror("setsockopt SO_RCVTIMEO");

    notify("PS5 mDNS v. %s\nby MeNToRzcR3w\nHostname: %s\nIPv4: %s",
           PROJECT_VERSION, MDNS_FQDN, ip_text);

    /* Initial announcements allow LAN clients to cache the host record. */
    send_announcement(sock, local_ip, MDNS_TTL);
    nanosleep(&pause_time, NULL);
    send_announcement(sock, local_ip, MDNS_TTL);
    next_announce = time(NULL) + (MDNS_TTL / 2);

    while (!g_stop) {
        uint8_t packet[PACKET_MAX];
        struct sockaddr_in source;
        socklen_t source_len = sizeof(source);
        ssize_t received;

        received = recvfrom(sock, packet, sizeof(packet), 0,
                            (struct sockaddr *)&source, &source_len);
        if (received >= 0) {
            (void)answer_query(sock, packet, (size_t)received,
                               &source, local_ip);
        } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            perror("recvfrom");
            break;
        }

        if (time(NULL) >= next_announce) {
            send_announcement(sock, local_ip, MDNS_TTL);
            next_announce = time(NULL) + (MDNS_TTL / 2);
        }
    }

    /* TTL=0 is the mDNS goodbye; remove the name from peer caches quickly. */
    send_announcement(sock, local_ip, 0);
    close(sock);
    puts("PS5 mDNS stopped.");
    return 0;
}
