# PS5-mDNS

**A lightweight IPv4 mDNS responder for PlayStation 5.** Advertises the hostname `ps5.local` on the local network, automatically mapped to the console's active LAN IPv4 address.

This payload supports installation through **PS5 Payload Manager (PLDMGR)**, the project available at [https://github.com/itsPLK/ps5-payload-manager](https://github.com/itsPLK/ps5-payload-manager). The repository-based installation method documented below has been tested with **PLDMGR v0.6.6**.

[GitHub repository](https://github.com/davidelaurino-code/PS5-mDNS) · [PLDMGR catalog URL](https://davidelaurino-code.github.io/PS5-mDNS/payloads.json) · [Latest release](https://github.com/davidelaurino-code/PS5-mDNS/releases/latest)

| | |
|---|---|
| Version | `0.1.0b` |
| Author | Davide Laurino |
| License | GPL-3.0-or-later |

## Installation

Two installation methods are available. **The recommended method is through PLDMGR**, which lists the payload in its catalog and makes future updates easier to discover. The repository installation procedure has been tested specifically with PLDMGR v0.6.6.

### Recommended: install through PLDMGR

1. Open PLDMGR and add this custom repository as a payload source:
   `https://davidelaurino-code.github.io/PS5-mDNS/payloads.json`
2. Refresh or reload the payload sources.
3. Find **PS5-mDNS** in the Networking category and install it.

PLDMGR downloads the ELF from the project's latest GitHub Release. The catalog also provides the SHA-256 checksum so PLDMGR can verify the downloaded file.

> The URL to add in PLDMGR is the **PLDMGR catalog URL above**, not the ordinary GitHub repository page URL.

### Alternative: download the ELF manually

1. Open the [latest GitHub Release](https://github.com/davidelaurino-code/PS5-mDNS/releases/latest).
2. Download `ps5-mDNS.elf` from its assets.
3. Load the ELF using the PS5 payload loader of your choice.

The ELF is also available directly at:
[`ps5-mDNS.elf`](https://github.com/davidelaurino-code/PS5-mDNS/releases/latest/download/ps5-mDNS.elf).

## What it does

- Publishes the single hostname **`ps5.local`**, mapped to the PS5's active LAN IPv4 address.
- Uses IPv4 multicast DNS at `224.0.0.251`, UDP port `5353`.
- Sends announcements at startup and refreshes the record every 60 seconds.
- Answers mDNS `A` and `ANY` queries for `ps5.local`.
- Sends a TTL-zero goodbye when it exits normally.
- Selects an active IPv4 address, preferring RFC1918 private addresses.
- Displays a startup notification on the PS5 screen.
- Sets its process name to `ps5-mDNS.elf`, independently of the filename used by the loader.

This is an mDNS responder, not a conventional DNS server: it does not listen on port 53, change network settings, forward DNS queries, or publish IPv6 / DNS-SD records.

The payload remains active while its process is running. Load it again after rebooting the console or restarting the homebrew environment.

## Build from source

### Requirements

- Linux (Windows users can use WSL).
- GNU Make and the C build tools required by the SDK.
- The [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk), installed separately.

Follow the SDK's [official installation instructions](https://github.com/ps5-payload-dev/sdk#readme). This project does not modify or redistribute the SDK.

Set `PS5_PAYLOAD_SDK` to the SDK installation directory (the directory containing `toolchain/prospero.mk`):

```sh
export PS5_PAYLOAD_SDK="$HOME/path/to/ps5-payload-sdk"
```

From the project directory, build the PS5 payload with:

```sh
make
```

The output is `dist/ps5-mDNS.elf`.

Optional native Linux build check:

```sh
make host
```

This creates `ps5-mDNS-linux`; it is only a Linux compilation check, not a PS5 payload. Use `make clean` to remove generated binaries.

## Project files and links

- Source code: [`src/ps5-mDNS.c`](src/ps5-mDNS.c)
- PLDMGR catalog: [`docs/payloads.json`](docs/payloads.json)
- PLDMGR icon data: [`docs/icons.json`](docs/icons.json)
- Releases: [GitHub Releases](https://github.com/davidelaurino-code/PS5-mDNS/releases)
- Repository: [github.com/davidelaurino-code/PS5-mDNS](https://github.com/davidelaurino-code/PS5-mDNS)

## License

GNU General Public License v3.0 or later. See [LICENSE](LICENSE).
