## 1. The `getaddrinfo()` Workflow (The Golden Pattern)
You asked this repeatedly because it's the most confusing part of modern networking.

### Why two structs? (`hints` vs `servinfo`)
- **`hints` (Input):** Your **filter**. You tell the OS what you want (e.g., "TCP only", "IPv4 only", "I am a server").
- **`servinfo` (Output):** The **menu**. The OS returns a linked list of *all* addresses matching your filter.
- **The Loop:** You must iterate through `servinfo` because the first address might fail (e.g., IPv6 disabled), but the second might work.

### The Critical Memory Safety Rule ⚠️
**Never access `p->ai_addr` after calling `freeaddrinfo(servinfo)`.**
- `freeaddrinfo` deletes the entire linked list.
- If you break out of the loop with pointer `p`, that pointer becomes invalid immediately after freeing.
- **Fix:** Save the data to local variables *before* freeing.
```c
// ✅ Correct Pattern
for (p = servinfo; p != NULL; p = p->ai_next) {
    if (socket(...) != -1) break;
}
if (p == NULL) { /* error */ }

// Save data BEFORE freeing
struct sockaddr *dest = p->ai_addr; 
socklen_t len = p->ai_addrlen;

freeaddrinfo(servinfo); // Now safe to free

// Use saved data
sendto(sockfd, buf, len, 0, dest, len);
```

### Understanding `AI_PASSIVE`
- **Server Mode:** `hints.ai_flags = AI_PASSIVE` + `node = NULL`.
  - Result: Returns `0.0.0.0` (IPv4) or `::` (IPv6).
  - Meaning: "Bind to **every** network card I have" (WiFi, Ethernet, Loopback).
- **Client Mode:** `hints.ai_flags = 0` + `node = "hostname"`.
  - Result: Returns the specific IP of that hostname.
- **Trap:** If you set `AI_PASSIVE` but provide a hostname (e.g., "localhost"), the flag is **ignored**, and you bind only to that specific IP (often causing connection refusals from outside).

---

## 2. Data Types: Why not just use `int` or `size_t`?
You asked why we use weird types like `socklen_t` and `ssize_t`.

| Type | Used For | Why not `int`/`size_t`? |
| :--- | :--- | :--- |
| **`socklen_t`** | Length of socket addresses | Kernel expects exactly 32-bit on most Unix systems. `size_t` might be 64-bit on your Mac, causing stack corruption. |
| **`ssize_t`** | Return value of `recv`/`send` | Must support **-1** for errors. `size_t` is unsigned; `-1` would wrap to a massive positive number. |
| **`pid_t`** | Process IDs | Ensures compatibility across different OS versions/architectures. |
| **`sa_family_t`** | Address Family (IPv4/IPv6) | Abstracts the underlying integer value. |

**Rule:** Always use the system-defined type for the specific job. It guarantees portability between 32-bit (Raspberry Pi) and 64-bit (Mac/Server) machines.

---

## 3. UDP vs. TCP: The Client Differences
You noticed UDP clients often skip `bind()` and `connect()`.

### TCP Client (Mandatory Steps)
1. `socket()`
2. `connect()` → **Performs Handshake**. Establishes a stream.
3. `send()` / `recv()`
*Why?* TCP is stateful. You cannot send data until the connection is verified.

### UDP Client (Optional Steps)
1. `socket()`
2. `sendto()` → **No handshake**. Just fires the packet.
*Why skip `connect()`?*
- Allows broadcasting/multicasting (sending to many).
- Allows changing destination per packet.
- **Note:** You *can* use `connect()` in UDP to lock the destination and use simple `send()/recv()`, which adds security (kernel drops packets from other IPs).

### The "Destination Address Required" Error
- **Cause:** Trying to use `send()` on a UDP socket that hasn't been `connect()`ed, OR accessing freed memory for the address in `sendto()`.
- **Fix:** Either use `sendto()` with a valid address struct, OR call `connect()` once before using `send()`.

---

## 4. Server Concurrency & Signals
You built a fork-based server and tested it rigorously.

### The Fork Model
- **Parent:** Loops forever on `accept()`. Spawns a child for every connection. Closes `new_fd` immediately.
- **Child:** Handles the specific client (`send`/`recv`), then `exit()`.
- **Zombie Processes:** When a child dies, it becomes a "zombie" until the parent reads its exit status.
  - **Fix:** Install a `SIGCHLD` handler with `waitpid(-1, NULL, WNOHANG)` to reap children automatically.

### Handling "Rude" Clients (Immediate Disconnect)
- **Problem:** If a client disconnects before the server sends data, the server tries to write to a closed socket.
- **Result:** Kernel sends `SIGPIPE` → Default action is **Terminate Program**.
- **Fix:** Add `signal(SIGPIPE, SIG_IGN);` in `main()`. Now `send()` just returns `-1` with `errno=EPIPE`, and the server survives.

---

## 5. Testing & Debugging Pipeline
You moved from Bash scripts to Python for robustness.

### Key Testing Concepts
1.  **Functional:** Does it return "Hello, world!"? (Use `socket` lib or `nc`).
2.  **Memory Safety:**
    - **Linux:** Use `valgrind`.
    - **macOS:** `valgrind` is broken. Use **AddressSanitizer** (`-fsanitize=address`) compiled into the binary.
    - **Note:** ASan + `fork()` is problematic on macOS. Skip this test on Mac or use threads instead of fork.
3.  **Concurrency:** Spawn 10 clients in parallel. Check if server crashes.
4.  **Zombies:** Run `ps` and grep for `<defunct>` after clients disconnect.
5.  **Edge Cases:** Connect and immediately disconnect (test `SIGPIPE` handling).

### Bash Pitfalls You Encountered
- **`grep -c` returns exit code 1 if count is 0.**
  - Fix: `count=$(grep -c "pattern" || true)`
- **`wait` hangs forever if a background job sticks.**
  - Fix: `timeout 10 wait` or use `sleep` with a check.
- **Variable expansion in tests:**
  - Fix: Always quote variables `"$VAR"` and ensure spaces in `[ ]` tests.

---

## 6. Network Interfaces & Binding
You asked: *"What does 'Bind to every network card' mean?"*

- **Analogy:** Your computer is a house with multiple doors (WiFi, Ethernet, Loopback).
- **Specific Bind (`192.168.1.5`):** Puts a sign on **one** door only. People knocking on other doors get ignored.
- **Wildcard Bind (`0.0.0.0` / `AI_PASSIVE`):** Puts a sign on **every** door.
- **How to check:** Run `ifconfig` (look for `en0`, `en1`) or `netstat -an | grep PORT` (look for `*.PORT` vs `127.0.0.1.PORT`).

---

## 7. Header File Cheat Sheet
| Header | Purpose | Key Functions |
| :--- | :--- | :--- |
| `<sys/socket.h>` | Core Networking | `socket`, `bind`, `listen`, `accept`, `send`, `recv` |
| `<arpa/inet.h>` | IP Conversion | `inet_ntop`, `inet_pton`, `htons` |
| `<netdb.h>` | DNS Resolution | `getaddrinfo`, `freeaddrinfo`, `gai_strerror` |
| `<unistd.h>` | OS Primitives | `close`, `fork`, `sleep`, `_exit` |
| `<string.h>` | Memory Ops | `memset` (crucial for zeroing structs!), `strlen` |
| `<signal.h>` | Signal Handling | `signal`, `sigaction`, `SIGCHLD`, `SIGPIPE` |

---

## 8. Common "Gotchas" Summary
1.  **Byte Order:** Network is Big Endian, Host is usually Little Endian. Use `htons()`/`ntohs()` unless `getaddrinfo` handles it.
2.  **Struct Padding:** Always `memset(&hints, 0, sizeof(hints))` before use. Garbage data causes random failures.
3.  **Portability:** Don't hardcode `AF_INET`. Use `AF_UNSPEC` and let `getaddrinfo` handle IPv4/IPv6.
4.  **Error Checking:** Always check return values of `socket`, `bind`, `connect`, `send`. Use `perror()` for immediate context.
5.  **MacOS Specifics:**
    - `valgrind` doesn't work well. Use ASan.
    - `gdb` requires code signing. Use `lldb`.
    - `malloc` nano zone warnings are harmless noise.

---

## 9. bind vs listen
This is one of the most common conceptual hurdles in networking. It feels redundant because `bind()` claims the port and `accept()` grabs the connection, so what does `listen()` actually *do*?

The short answer: **`bind()` reserves the phone number, but `listen()` turns on the ringer and installs the voicemail box.**

Without `listen()`, your server has a phone number, but the phone is unplugged. If someone calls, the network simply rejects them immediately.

Here is the detailed breakdown of why `listen()` is a mandatory, distinct step.

---

### 1. The Missing Piece: The "Backlog Queue"
TCP is a stream protocol. Establishing a connection isn't instant; it requires a **3-Way Handshake** (SYN → SYN-ACK → ACK). This takes time and network round-trips.

If 50 people try to connect to your server at the exact same millisecond:
- Your program is likely busy handling a previous client or just sitting in `accept()`.
- It cannot run the handshake code for all 50 people instantly.

**`listen(sockfd, backlog)` solves this by telling the Kernel:**
> "Please start accepting handshakes on my behalf. Put incoming connection requests into a **waiting line (queue)**. I will come pick them up one by one using `accept()`."

- **The Queue**: The kernel holds partially completed or fully completed handshakes here.
- **The `backlog` argument**: Tells the kernel how many people can wait in line before new callers get a "Busy Signal" (`ECONNREFUSED`).

**Without `listen()`:**
- The kernel sees an incoming SYN packet.
- It checks the socket state.
- It sees the socket is `BOUND` but not `LISTENING`.
- It immediately sends a **RST (Reset)** packet back to the client.
- **Result:** The client gets "Connection Refused."

---

### 2. The State Machine Transition
Sockets have internal states. You cannot jump from "Bound" to "Accepting" without passing through "Listening."

| State | Function Call | Meaning |
| :--- | :--- | :--- |
| **CLOSED** | `socket()` | Socket exists, but no address. |
| **BOUND** | `bind()` | Socket has an IP/Port. **Passive.** Cannot receive connections yet. |
| **LISTEN** | `listen()` | Socket is **Active**. Kernel starts processing SYNs and filling the queue. |
| **ESTABLISHED** | `accept()` | Moves a connection from the Queue to a new socket for data transfer. |

You literally **cannot** call `accept()` on a socket that hasn't been put into the `LISTEN` state. The system call will fail with `EINVAL` (Invalid argument).

---

### 3. Analogy: The Restaurant Host Stand

Imagine your server is a restaurant.

1.  **`socket()`**: You rent the building.
2.  **`bind()`**: You put the address "123 Main St" on the door. Now people know where you are.
    *   *Status:* The building exists, but the doors are locked. No one can enter.
3.  **`listen()`**: You hire a **Host** and open the front door.
    *   The Host stands at the entrance (Kernel Queue).
    *   When guests arrive, the Host says, "Welcome! Please wait in the lobby."
    *   The lobby has limited seats (the `backlog` number, e.g., 10).
    *   If the lobby is full, the Host tells new guests, "Sorry, we're full, go away" (`Connection Refused`).
4.  **`accept()`**: You (the waiter) walk to the lobby, take the first guest from the queue, and seat them at a table (new socket) to serve food (data).

**Why can't you skip the Host (`listen`)?**
If you skip `listen`, there is no one at the door to let guests in or manage the lobby. Even if you are ready to seat someone (`accept`), the guests can't get past the locked front door.

---

### 4. Why separate `bind` and `listen`?
You might ask: *"Why not combine them? Why make me call two functions?"*

**Reason: Flexibility.**
Sometimes you want to **bind** to a port (reserve it) but **not** be ready to accept connections yet.
- **Example:** A server that loads a huge database into memory before accepting users.
    1.  `bind()` (Reserve port 80 so no other app takes it).
    2.  *Load 5GB of data into RAM (takes 30 seconds).*
    3.  `listen()` (Okay, now open the doors!).

If `bind` automatically started listening, clients would try to connect during those 30 seconds while your server wasn't ready, leading to failed connections. Separating them gives you control over exactly when you go "live."

---

### 5. Code Consequence
If you remove `listen()` from your code:

```c
// ❌ BROKEN CODE
sockfd = socket(...);
bind(sockfd, ...); 
// Missing listen()!

// This will FAIL immediately with error: EINVAL (Invalid argument)
// Because the kernel says: "This socket isn't listening!"
new_fd = accept(sockfd, ...); 
```

**Error Output:**
```text
accept: Invalid argument
```

### Summary
| Function | Role | Analogy |
| :--- | :--- | :--- |
| **`bind()`** | Claims the address. | Putting your name on the mailbox. |
| **`listen()`** | **Enables the queue.** Starts the handshake process. | Hiring a receptionist to answer the phone and hold callers. |
| **`accept()`** | Retrieves a finished connection. | Picking up the phone to talk. |

**`listen()` is the switch that transforms a passive socket into an active server.** Without it, the kernel ignores incoming connection requests entirely.

---

## Slightly Advanced techniques

### Blocking

Calls such as recvfrom, accept are blocking in nature. the server just sits until the packet arrives.
To make the socket non-blocking, we have to add fcntl() after the socket() call.

```c
sockfd = socket(inet, sock_stream, 0);
fcntl(sockfd, F_setfl, O_nonblock);
```

This isn't that useful because it a kind of "poll" for data. it sucks up the cpu time if the data isn't found.
A better approach is to poll when there's data waiting to be read.

### poll()- synchronous i/o multiplexing
poll() is horribly slow when it comes to giant numbers of connections. In those circumstances, you'll get better performance
out of an event library such as libevent that attempts to use the fastest possible method available on your system.
The poll() systemcall can used to avoid polling. in a nutshell, we're going to as os to the work for us, and let us
know when some data is ready to read on which sockets. in the meantime, our process can sleep, saving resources.

The gameplan is to keep an array of `struct pollfd` with information about which socket descriptors we want to moniter,
and what kind of events we want to moniter for. The os will block on the poll() call until one of the those events 
occurs / until a user-specified timeout occurs.

a listen()ing socket will return "ready to read" when a new incoming connection is ready to be accept()ed.

```c
#include <poll.h>
int poll(struct pollfd fds[]], nfds_t nfds, int timeout);
```

fds - array of socket information
nfds - count of elements in array that have had an event occur.

Let’s have a look at that struct:
```c
struct pollfd {
    int fd; // the socket descriptor
    short events; // bitmap of events we're interested in
    short revents; // on return, bitmap of events that occurred
};
```



