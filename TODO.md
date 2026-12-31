# To do

Features planned for pcat. Bugs are tracked in [BUGS.md](BUGS.md).

## Server

- [ ] **Automatic message to clients.** An option for automatically messaging clients that connect to the server.
- [ ] **Run in the background.** An option for daemonizing the server.
- [ ] **Listen over UDP.** Connecting with `-u` already works, but `-l -u` stops with "Operation not supported".

## Scanning

- [ ] **SYN scan.** `-sS` is accepted, but does nothing yet. Needs root privileges.
- [ ] **UDP scan.** `-sU` is accepted, but does nothing yet.
- [ ] **Service names.** Show which service usually runs on an open port, based on `/etc/services`.
- [ ] **Use `epoll()` for scans** instead of `poll()`. Related to bug 1, which is about how the scanner waits for answers.

## Other

- [ ] **Ping.** Send ICMP packets to a host and show the results. `-p` is listed as ping in the help text, but sets the source port for now (bug 17).

## Done

- [x] TCP connections
- [x] UDP connections, when connecting to a host
- [x] Chat server
- [x] TCP scan (open bugs are in BUGS.md)
