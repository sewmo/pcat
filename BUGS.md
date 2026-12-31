# Bugs

Known bugs in pcat, ordered from critical to low priority. Each entry says where the bug is, what happens and why. Fixes are left out on purpose.

- **Last checked:** 31 December 2026, by running each case on a scratch build unless noted otherwise.
- **Line numbers** match the code at that point and shift as files are edited, so the function name is given too.
- **Numbers are fixed.** They stay the same when a bug is closed, so commits can refer to them.

## Overview

| # | Priority | Status | Bug | File |
|---|---|---|---|---|
| 1 | Critical | Open | Scan misses open ports when there is network delay | `scan.c` |
| 2 | Critical | **Fixed** | Long arguments overflow the config struct | `args.c` |
| 3 | Critical | Open | One disconnecting client can kill the server | `funcs.c` |
| 4 | High | Open | `-l` with a hostname or IPv6 address can listen on every interface | `funcs.c` |
| 5 | High | Open | Connect mode only tries the first address, over IPv4 | `funcs.c` |
| 6 | High | Open | Scanner repeats the first address | `scan.c` |
| 7 | High | Open | IPv6 scans report every port closed | `scan.c` |
| 8 | High | Open | 100% CPU use while idle | `funcs.c` |
| 9 | High | Open | Data piped into a listener is lost | `funcs.c` |
| 10 | High | Open | Messages to slow or new clients are dropped | `funcs.c` |
| 11 | High | Open | An `-o` file that can't be opened crashes pcat | `funcs.c` |
| 12 | Medium | Open | Last port in a range is skipped | `scan.c` |
| 13 | Medium | Open | Malformed ranges aren't rejected | `scan.c` |
| 14 | Medium | Open | `-m` isn't validated | `args.c`, `funcs.c` |
| 15 | Medium | **Fixed** | Invalid ports are accepted | `args.c` |
| 16 | Medium | Open | The end of the input is never signalled | `funcs.c` |
| 17 | Medium | Open | `-s` doesn't set the source port | `args.c` |
| 18 | Medium | Open | Long scan options consume the target | `args.c` |
| 19 | Medium | Open | Addresses and ports are confused with each other | `args.c` |
| 20 | Medium | Open | Restarting the server can fail | `funcs.c` |
| 21 | Medium | Open | Running out of file descriptors is handled badly | `funcs.c`, `scan.c` |
| 22 | Low | Open | Status text mixes with received data | `funcs.c` |
| 23 | Low | Open | `-o` can produce wrong files | `funcs.c` |
| 24 | Low | Open | UDP datagrams are mishandled in connect mode | `funcs.c` |
| 25 | Low | Open | Scan output can be wrong | `scan.c` |
| 26 | Low | Open | The committed `pcat` binary is outdated | `pcat` |
| 27 | Low | Open | A bad `-a` address is not rejected | `funcs.c` |
| 28 | Low | Open | A failed connection exits with a success status | `funcs.c`, `pcat.c` |
| 29 | Low | Open | Building from a fresh clone fails without a manual step | `Makefile` |
| 30 | Low | Open | Wrong or badly formatted messages | `funcs.c`, `args.c` |

## Critical

### 1. Scan misses open ports when there is network delay

**Where:** `src/scan.c:143-174`, `scan_tcp`

**What happens:** Open ports on a remote host are reported as closed. With a simulated delay of 20 ms each way, a scan of 1000 ports found 0 or 1 of 6 open ports and marked almost all the others as "Poll timeout". With 5 ms each way, it found 3 or 4. Without delay, it found all 6.

**Why:** The scanner starts up to 1000 connections and then calls `poll()` once. `poll()` returns as soon as any one socket is ready, not when all of them are, and the 200 ms timeout is only a maximum. A refusal from a closed port also counts as ready. Every socket that isn't ready at that moment is reported closed and shut, although its answer may still be on the way. "No answer yet" and "never answered" are treated the same.

**Why it's easy to miss:** On localhost, answers arrive almost instantly, so the scan looks correct.

### 3. One disconnecting client can kill the server

**Where:** `src/funcs.c:41-56`, `send_all`. Called from `process_listen` at 313 (chat echo) and 328 (the server's own input), and from `process_connect` at 398.

**What happens:** The whole server exits because of one client, and everyone else is disconnected. There are two ways this happens:

- **Connection reset:** `send` returns -1 and `send_all` exits the program with code 2.
- **Normal close:** the first send to the closed client still succeeds, but its machine answers with a reset. The next send raises SIGPIPE, which kills the process by default. This happens before `send` returns, so the error check never runs and nothing is printed.

**Why:** `send_all` treats any failed send as fatal to the program, though only one connection is affected. SIGPIPE isn't accounted for.

**When:** It's a race. The server has to send to the client before it handles that client's disconnect, so both must fall in the same loop round. For testing, it can be triggered reliably by pausing the server, sending from two clients while a third disconnects, and then resuming the server.

**Expected behaviour:**

| Situation | Expected result |
|---|---|
| Send to one client fails | Server keeps running |
| The failed client | Removed and closed, as when `recv` fails |
| Everyone else | Still gets the message |
| Peer already closed | An ordinary send error, not a fatal signal |
| Without `-k` | Server ends, as it does now when its only client leaves |
| Connect mode | Exiting with an error is fine: its only peer is gone |

**Watch out for:** `remove_fd` shifts later clients to the left. Line 313 is in the inner loop over receivers, so removing a client there can also move the sender that the outer loop points to.

## High

### 4. `-l` with a hostname or IPv6 address can listen on every interface

**Where:** `src/funcs.c:157-160`, `create_listen_socket`

**What happens:** `-l localhost` and `-l ::1` both listened on `0.0.0.0`, which exposes the server to the network. An optimised build failed to bind instead.

**Why:** `inet_aton` only understands IPv4 addresses, and its failure result is ignored. The address variable stays uninitialised, so the result depends on whatever was in memory.

### 5. Connect mode only tries the first address, over IPv4

**Where:** `src/funcs.c:102-127`, `create_connect_socket`

**What happens:** `pcat localhost <port>` failed twice on the IPv6 address while an IPv4 listener was running. The error message shows `0.0.0.0`.

**Why:** The loop advances `p`, but its body always uses `servinfo`, the first result. The socket is always created as IPv4, whatever the address family. The message is wrong because an IPv6 address is read as if it were IPv4.

### 6. Scanner repeats the first address

**Where:** `src/scan.c:74-78`, `scan_tcp`

**What happens:** A host with several addresses has its first one scanned several times, and the others never. For example, scanning `localhost` tried `::1` twice and missed the ports open on `127.0.0.1`.

**Why:** Every slot in the `nodes` array is filled with `servinfo`, the head of the list, instead of the current entry.

### 7. IPv6 scans report every port closed

**Where:** `src/scan.c:126-128`, `scan_tcp`

**What happens:** Scanning `::1` found 0 open ports while 6 were listening.

**Why:** The address length passed to `connect` is that of an IPv4 address structure. That's too short for IPv6, so every call fails immediately.

### 8. 100% CPU use while idle

**Where:** `src/funcs.c:247`, `process_listen`, and `src/funcs.c:350`, `process_connect`

**What happens:** One CPU core is fully used as soon as a connection exists, even if nothing is sent. `pcat -l < /dev/null` does the same with no clients. So does an input that can't be read, such as a folder. With `-vv`, that also printed 24 MB of error messages in half a second.

**Why:** `POLLOUT` is always requested, and an idle socket is almost always writable, so `poll()` never sleeps. Separately, standard input that has ended or keeps failing always counts as readable, and it's never taken out of the watched list.

### 9. Data piped into a listener is lost

**Where:** `src/funcs.c:204` and `213-222`, `process_listen`

**What happens:** With `pcat -l < file`, anything read before a client connects is discarded.

**Why:** Standard input is read even when nobody is connected, and `send_len` is reset at the start of the next round.

### 10. Messages to slow or new clients are dropped

**Where:** `src/funcs.c:310-317` and `325-332`, `process_listen`

**What happens:** A client that reads slowly gets a stream with gaps: 1.8 MB of 41 MB arrived in a test. A client that joins in the same round as a message also misses it. The notice is only shown with `-v`.

**Why:** If a client isn't marked writable in that round, its message is skipped and not kept for later. A new client has no poll result yet, so it counts as not writable.

### 11. An `-o` file that can't be opened crashes pcat

**Where:** `src/funcs.c:30-31`, `save_to_file`

**What happens:** A segmentation fault when the first data arrives, for example with a folder that doesn't exist.

**Why:** The result of `fopen` isn't checked, so a null pointer is passed to `fwrite`.

## Medium

### 12. Last port in a range is skipped

**Where:** `src/scan.c:80` and `107`, `scan_tcp`

**What happens:** `-r 80` scans nothing, and `-r 1-65535` misses port 65535.

**Why:** The end of the range is treated as exclusive. The default range only works because it ends at 65536.

### 13. Malformed ranges aren't rejected

**Where:** `src/scan.c:45-55`, `scan_tcp`

**What happens:**

- `-r -` crashes.
- `-r 100-50` reports "-50 Closed ports".
- `-r 100-` scans nothing.
- `-r abc` is accepted and reports "-1 Closed ports".
- `-r 5-10-90` scans from 5 to 90.

**Why:** The parts of the range are used without checking that they exist, are numbers or are in the right order. For `-r -`, `strtok` returns a null pointer.

### 14. `-m` isn't validated

**Where:** `src/args.c:148`, `parse_args`, and `src/funcs.c:185-201`, `process_listen`

**What happens:** With `-k`:

- Negative values write outside the array. `-m -1` seems to work, but only by luck.
- `0` and `abc` start a server that rejects every client. `3x` counts as 3.
- 2,000,000 overflows the stack.
- If the value is close to or above the open-file limit, `poll` fails and the server exits.

**Why:** The number sets the size of an array on the stack directly, with no lower or upper limit. Text that isn't a number silently becomes 0.

### 16. The end of the input is never signalled

**Where:** `src/funcs.c:387-401`, `process_connect`, and `212-222`, `process_listen`

**What happens:** With `pcat host port < file`, the receiver never learns that the transfer is finished, and pcat keeps running. A listener whose input ends does the same to its clients.

**Why:** Reading end-of-file gives a length of 0, which looks the same as "nothing to send".

### 17. `-s` doesn't set the source port

**Where:** `src/args.c:139-141` and `168-179`, `parse_args`

**What happens:** `-s 5555` is silently ignored. `-p`, documented as ping, sets the source port instead.

**Why:** `-s` is shared with the scan options and only recognises `S`, `U` and `T`. Anything else is ignored without an error.

### 18. Long scan options consume the target

**Where:** `src/args.c:121-123`, `parse_args`

**What happens:** `--scan-tcp 127.0.0.1` fails to resolve an empty address.

**Why:** The three long scan options are declared as needing an argument, so the address is taken as the option's value.

### 19. Addresses and ports are confused with each other

**Where:** `src/args.c:216-224`, `parse_args`. Affects listen, chat and scan modes.

**What happens:** `2001:db8::1` and `3com` are taken as ports and rejected with an error about a port. `abc` or `-5` in the port position is taken as an address.

**Why:** The code guesses from the text alone: with a dot or a non-digit at the start it's an address, otherwise it's a port. Position isn't considered.

### 20. Restarting the server can fail

**Where:** `src/funcs.c:152-167`, `create_listen_socket`

**What happens:** "Address already in use" when starting the server again shortly after it stopped.

**Why:** If the server closes a connection first, the kernel holds on to that port for a while. By default, a new socket isn't allowed to bind to it during that time.

### 21. Running out of file descriptors is handled badly

**Where:** `src/funcs.c:228-233`, `process_listen`, and `src/scan.c:115-124`, `scan_tcp`

**What happens:** The server exits and drops all its clients. The scanner stops with an error about non-blocking mode, which isn't the real problem.

**Why:** Any failure of `accept` is treated as fatal. In the scanner, the result of `socket()` isn't checked, so the failure only shows up one step later.

## Low

### 22. Status text mixes with received data

**Where:** `src/funcs.c:374`, `process_connect`. Also the messages in `create_connect_socket` (107-108, 119-121, 133) and the `-v` messages in `process_listen`.

**What happens:** "Server has terminated the connection" ends up inside the file when output is redirected.

**Why:** The message is printed to standard output, the same place as the received data. Some error messages, such as "Failed to connect", go there too.

### 23. `-o` can produce wrong files

**Where:** `src/funcs.c:28-38`, `save_to_file`

**What happens:** A second transfer to the same file is added after the first. A full disk isn't reported: writing to `/dev/full` ended with a success status.

**Why:** The file is opened in append mode. Writes are buffered, so errors often only appear in `fclose`, and its result is ignored.

### 24. UDP datagrams are mishandled in connect mode

**Where:** `src/funcs.c:366-376`, `process_connect`

**What happens:** Anything over 2048 bytes is cut off, and an empty datagram ends the program.

**Why:** The part of a datagram that doesn't fit in the buffer is thrown away. A length of 0 means "disconnected" in TCP, but it's a valid empty message in UDP.

### 25. Scan output can be wrong

**Where:** `src/scan.c:179` (time) and `128-160` (false positives), `scan_tcp`

**What happens:**

- The elapsed time shows values like "200272ms" for a scan that took 0.2 seconds.
- Scanning your own machine's high ports can show open ports that don't exist. This happened in 5 of 8 test runs.

**Why:** Microseconds are labelled as milliseconds. For the false positives, the system can give a socket the same port it's connecting to, so it connects to itself.

### 26. The committed `pcat` binary is outdated

**Where:** `pcat` in the project root

**What happens:** Anyone who runs it without building gets the old bugs. For example, it still sends 2048 bytes for a 3-byte message.

**Why:** It was committed with the first version and hasn't been updated since.

### 27. A bad `-a` address is not rejected

**Where:** `src/funcs.c:73-84` and `105-111`, `create_connect_socket`

**What happens:** With `-a ::1` or `-a nonsense`, pcat prints a bind error and then connects from an address chosen by the system.

**Why:** As in bug 4, the failure result of `inet_aton` is ignored. IPv6 source addresses are also placed in an IPv4 structure, which can't hold them.

### 28. A failed connection exits with a success status

**Where:** `src/funcs.c:267-275`, `process_listen`, and `main` in `src/pcat.c`

**What happens:** Without `-k`, the server exits with status 0 even if its client's connection was reset. A script receiving a file can't tell that it may be incomplete.

**Why:** `process_listen` returns in the same way after a normal close and after an error, and `main` always returns 0. Connect mode already exits with 2 in this case.

### 29. Building from a fresh clone fails without a manual step

**Where:** `Makefile`

**What happens:** `make` stops with an error until `build/` is created by hand, as the README explains. After building, git shows `build/` as untracked and `pcat` as modified.

**Why:** Only `make clean` creates the folder. There is no `.gitignore`, and the binary is tracked (bug 26).

### 30. Wrong or badly formatted messages

**Where:** `src/funcs.c:49`, `219` and `391`, and `src/args.c:90-92`

**What happens:**

- A failed send is reported as "pcap" instead of "pcat".
- The error for unreadable input has no line break, so repeated messages run together.
- The help text says scans cover ports 1-65536, but the highest port is 65535.

**Why:** These are mistakes in the text itself.

## Fixed

### 2. Long arguments overflow the config struct

**Where:** `src/args.c`, `parse_args`: `-o`, `-a`, `-r`, and the address in every mode

**What happened:** Arguments of 64 characters or more were copied into 64-byte fields, overwriting neighbouring memory.

**Checked:** All five places accept 63 characters and reject 64 and 300.

### 15. Invalid ports are accepted

**Where:** `src/args.c`, `parse_args`: `-p` and the destination port in every mode

**What happened:** `abc` fell back to port 1337, `80abc` counted as 80, and `70000` wrapped around to 4464.

**Checked:** Only 1-65535 is accepted, and text with non-digits is rejected. In listen, chat and scan modes, `abc` is still taken as an address, which is bug 19.

### Fixed before this list was started

These were found in an earlier review and fixed in commit 85dd1de, so they have no number here:

- Messages and `-o` files were padded to 2048 bytes.
- Large uploads in connect mode lost data.
- A failed read from standard input sent the program's own memory to the other side.
- Received data was printed as text, which cut off binary data and could read past the buffer.
- A client that disconnected could crash the server, or send 2048 empty bytes to another client.
- A reset while receiving stopped the whole server. The sending side is still open as bug 3.
- Rejected and disconnected clients, and some scanner sockets, were never closed.

## Not counted as bugs

- SYN scans, UDP scans, ping and listening over UDP are unfinished features, listed in the README.
- The README still says files saved with `-o` are filled up with empty bytes. That's already fixed: a 300,000-byte transfer to a new file was identical.
- Since bug 2 was fixed, file names and addresses over 63 characters are refused. Longer ones can be valid (host names go up to 253 characters), but this is a limit with a clear error, not a fault.
