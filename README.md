# pcat

A network tool for connections, chatting and port scanning, inspired by netcat, in C.

**Created:** 7 July 2026 or earlier  
**Last changed:** 7 July 2026

> **Status:** Unfinished. TCP connections, chat and TCP scans work. Listening over UDP and the other scans don't yet.

## About

pcat can connect to a host, wait for connections, run a small chat server and find open ports. The scanner tries up to 1000 ports at the same time. It uses normal connections, so it doesn't need root, but it's slower than a SYN scan.

The name combines "packet" and "concatenate", like ncat combines "network" and "concatenate".

## Tools and libraries

- GCC and Make
- C standard library
- Linux

## Building

```
git clone https://github.com/sewmo/pcat.git
cd pcat
mkdir -p build
make
```

## Usage

```
$ ./pcat example.com 80              # connect to a host
$ ./pcat -l 1337                     # wait for a connection
$ ./pcat -c -k 1337                  # start a chat server
$ ./pcat -sT -r 1-1024 192.0.2.1     # scan ports
```

| Option | Meaning |
|---|---|
| `-l` | Listen for a connection |
| `-k` | Keep listening, and accept several connections |
| `-c` | Chat server. Messages are passed on to all other clients |
| `-m <number>` | Maximum number of connections |
| `-u` | Use UDP when connecting |
| `-o <file>` | Save received data to a file |
| `-sT` | TCP scan |
| `-r <first-last>` | Ports to scan |
| `-a <address>` | Source address |
| `-v` | More output. Can be repeated up to three times |
| `-z` | Print the configuration |
| `-h` | List all options |

The default port is 1337. Only scan computers that you own or have permission to test.

## To do

- SYN and UDP scans. `-sS` and `-sU` are accepted, but do nothing.
- Listening over UDP.
- Ping.
- Showing which service usually runs on an open port.
- Running the server in the background.

## Known bugs

- The last port of a range isn't scanned.
- `-s` doesn't set the source port. `-p`, which is listed as ping, sets it instead.
- Files saved with `-o` are filled up with empty bytes, so file transfers don't give an exact copy.

## License

MIT, see [LICENSE](LICENSE).
