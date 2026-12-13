# PS5-mDNS

**A minimal IPv4 mDNS responder payload for PlayStation 5.**

| | |
|---|---|
| Version | `0.1.0b` |
| Author | `Davide Laurino` |
| License | GPL-3.0-or-later |

## What it does

Publishes the single hostname **`ps5.local`**, mapped to the PS5's active LAN IPv4 address.

- IPv4 multicast DNS: `224.0.0.251`, UDP port `5353`.
- Sends startup announcements and refreshes the record every 60 seconds.
- Answers mDNS `A` and `ANY` queries for `ps5.local`.
- Sends a TTL-zero goodbye when it exits normally.
- Selects an active IPv4 address at startup, preferring RFC1918 private addresses.
- Displays a startup notification on the PS5 screen.
- Sets its process name to `ps5-mDNS.elf`, independently of the ELF loader's filename.
- Does not provide conventional DNS, listen on port 53, configure the network, or publish IPv6 / DNS-SD records.

The hostname and project version are defined as constants at the beginning of `src/ps5-mDNS.c`.

## Usage

Build the payload and load `dist/ps5-mDNS.elf` using an ELF loader of your choice. The loading method is outside the scope of this project.

The payload remains active while its process is running. Load it again after rebooting the console or restarting the homebrew environment.

## Build

### Prerequisites

- A Linux environment.
- GNU Make and the C build tools required by the SDK.
- The **PS5 Payload SDK**, installed separately.

This project uses the PS5 Payload SDK maintained in its own repository:

- [Official GitHub repository](https://github.com/ps5-payload-dev/sdk)
- [Official releases](https://github.com/ps5-payload-dev/sdk/releases)
- [SDK installation instructions and documentation](https://github.com/ps5-payload-dev/sdk#readme)

Install the SDK by following its official documentation. This project does not modify or redistribute the SDK.

### Configure the SDK location

Set the environment variable `PS5_PAYLOAD_SDK` to the SDK installation directory. Use the directory that contains `toolchain/`, `bin/`, and `target/` (in particular, `toolchain/prospero.mk`).

For example, in Bash:

```sh
export PS5_PAYLOAD_SDK="$HOME/path/to/ps5-payload-sdk"
```

To keep this setting for future terminal sessions, add the export line to your shell startup file, such as `~/.bashrc` (Bash) or `~/.zshrc` (Zsh), then open a new terminal session. Replace the example path with the actual location of your SDK installation.

On Windows, use a Linux environment such as WSL and follow the setup instructions for that Linux environment.

### Compile

From the repository directory, run:

```sh
make
```

The PS5 payload is generated at:

```text
dist/ps5-mDNS.elf
```

The repository can be located wherever you prefer; the output remains inside its `dist/` directory.

To remove generated binaries:

```sh
make clean
```

An optional native Linux compilation check is available:

```sh
make host
```

This creates `ps5-mDNS-linux`. It is only a Linux build check and is **not** a PS5 payload.

## Italiano

**PS5-mDNS** è un payload per PlayStation 5 che pubblica il singolo hostname **`ps5.local`**, associandolo all'indirizzo IPv4 LAN attivo della console.

- DNS multicast IPv4: `224.0.0.251`, porta UDP `5353`.
- Invia annunci all'avvio e aggiorna il record ogni 60 secondi.
- Risponde alle query mDNS di tipo `A` e `ANY` per `ps5.local`.
- Invia un goodbye con TTL zero quando termina normalmente.
- Seleziona un indirizzo IPv4 attivo, dando preferenza agli indirizzi privati RFC1918.
- Mostra una notifica di avvio direttamente sullo schermo della PS5.
- Imposta il nome del processo su `ps5-mDNS.elf`, indipendentemente dal nome del file usato dal loader.
- Non è un server DNS tradizionale, non utilizza la porta 53, non modifica la configurazione di rete e non pubblica record IPv6 o DNS-SD.

Hostname e versione del progetto sono definiti come costanti all'inizio di `src/ps5-mDNS.c`.

### Utilizzo

Compilare il payload ed eseguire `dist/ps5-mDNS.elf` con il loader preferito. Il metodo di caricamento non rientra nello scopo del progetto.

Il payload resta attivo finché il relativo processo è in esecuzione. Dopo un riavvio della console o dell'ambiente homebrew è necessario caricarlo nuovamente.

### Compilazione

#### Prerequisiti

- Un ambiente Linux.
- GNU Make e gli strumenti di compilazione C richiesti dall'SDK.
- **PS5 Payload SDK**, da installare separatamente.

Questo progetto utilizza il PS5 Payload SDK, mantenuto nel suo repository dedicato:

- [Repository GitHub ufficiale](https://github.com/ps5-payload-dev/sdk)
- [Release ufficiali](https://github.com/ps5-payload-dev/sdk/releases)
- [Istruzioni ufficiali di installazione e documentazione](https://github.com/ps5-payload-dev/sdk#readme)

Installare l'SDK seguendo la sua documentazione ufficiale. Questo progetto non modifica né ridistribuisce l'SDK.

#### Configurazione del percorso dell'SDK

Impostare la variabile d'ambiente `PS5_PAYLOAD_SDK` affinché punti alla directory di installazione dell'SDK. Utilizzare la directory che contiene `toolchain/`, `bin/` e `target/` (in particolare `toolchain/prospero.mk`).

Ad esempio, con Bash:

```sh
export PS5_PAYLOAD_SDK="$HOME/percorso/ps5-payload-sdk"
```

Per mantenere la configurazione nelle sessioni future, aggiungere la riga `export` al file di avvio della propria shell, ad esempio `~/.bashrc` (Bash) oppure `~/.zshrc` (Zsh), quindi aprire una nuova sessione del terminale. Sostituire il percorso di esempio con quello effettivo dell'SDK.

Su Windows, utilizzare un ambiente Linux come WSL e seguire le istruzioni relative a tale ambiente Linux.

#### Compilazione

Dalla directory della repository, eseguire:

```sh
make
```

Il payload PS5 viene generato in:

```text
dist/ps5-mDNS.elf
```

La repository può essere collocata dove si preferisce: il risultato sarà sempre nella sua directory `dist/`.

Per eliminare i binari generati:

```sh
make clean
```

È disponibile anche un controllo facoltativo di compilazione nativa Linux:

```sh
make host
```

Questo comando genera `ps5-mDNS-linux`. È soltanto un controllo di compilazione Linux e **non** è un payload PS5.

## License

GNU General Public License v3.0 or later. See [LICENSE](LICENSE).
