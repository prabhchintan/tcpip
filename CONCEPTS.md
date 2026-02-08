# TCP/IP Concepts

Technical overview of the networking concepts implemented in this project.

---

## 1. The Big Picture

When you send data over a network, it goes down a "stack" of layers:

```
Your App: "GET /index.html"
    ↓
+---------+
|   TCP   |  Transport Layer
+---------+  Breaks data into "segments", adds sequence numbers (for ordering) and checksums (for errors).
    ↓
+---------+
|   IP    |  Network Layer
+---------+  Adds source/dest IP addresses. Figures out the route across the internet.
    ↓
+---------+
| Network |  Link/Physical Layer
+---------+  Turns bits into electricity/light/radio waves (Ethernet, WiFi).
```

**Key insight**: The operating system handles TCP and IP for you.  
You just use the **Socket API** to plug into this system.

---

## 2. What is TCP?

**TCP = Transmission Control Protocol**

Think of it like a **phone call**:
1. **Connection**: You dial and wait for an answer.
2. **Reliability**: If you don't hear "uh-huh", you repeat yourself.
3. **Ordering**: Words arrive in order.

TCP guarantees:
- ✅ **In-order delivery**: Data arrives in the exact order it was sent.
- ✅ **No data loss**: It automatically resends lost packets.
- ✅ **No corruption**: It uses checksums to detect errors.

---

## 3. The Lifecycle of a Connection

### Step A: The Handshake (Dialing)
Before sending data, TCP establishes a stateful connection using a "three-way handshake":

```
    Client (You)                 Server
         |                          |
         |---- SYN (Seq=0) -------->|  "Hi, I want to connect!"
         |                          |
         |<--- SYN, ACK (Ack=1) ----|  "Sure! I acknowledge you."
         |                          |
         |---- ACK (Seq=1) -------->|  "Great, let's talk."
         |                          |
         |===== ESTABLISHED ========|
```
*You don't write this code.* The `connect()` function does this for you automatically!

### Step B: Data Transfer (Talking)
Data is broken into chunks (packets).
- If packet #1 arrives after packet #2, TCP allows the OS to reorder them before giving them to your app.
- If a packet is missing, TCP asks the sender to resend it.

### Step C: Teardown (Hanging Up)
Closing is also a handshake:
1. Client sends **FIN** ("I'm done").
2. Server sends **ACK** ("Roger that").
3. Server sends **FIN** ("I'm done too").
4. Client sends **ACK** ("Bye").

---

## 4. Sockets: The API

A **socket** is your handle to the network.

| Function | Analogy | Description |
|----------|---------|-------------|
| `socket()` | Buy a phone | Creates an endpoint for communication. |
| `bind()` | Assign number | (Server only) Claims a specific port (e.g., 8080). |
| `listen()` | Turn on ringer | (Server only) Waits for incoming calls. |
| `accept()` | Answer call | (Server only) Picks up when someone calls. |
| `connect()` | Dial number | (Client only) Starts the handshake. |
| `send()` | Speak | Sends data. NOTE: Might not send *all* data at once! |
| `recv()` | Listen | Waits for data to arrive. |
| `close()` | Hang up | Ends the connection. |

---

## 5. Addresses and Ports

To talk to someone, you need two things:
1. **IP Address**: Who is the computer? (e.g., `127.0.0.1` or `93.184.216.34`)
   - `127.0.0.1` is special: it always means "this computer" (localhost).
2. **Port Number**: Which program on that computer?
   - Think of IP as the apartment building address, and Port as the apartment number.
   - Web servers usually live at port 80 (HTTP) or 443 (HTTPS).

---

## 6. Common Pitfalls for Beginners

- **Partial Sends**: `send()` might return a number smaller than the data you gave it! You must loop until everything is sent (see `send_all` in the code).
- **Endianness**: Computers store numbers differently (Big Endian vs Little Endian).
   - Network standard is Big Endian.
   - Use `htons()` (Host to Network Short) to flip bytes correctly.
- **Blocking**: Functions like `recv()` will freeze your program until data arrives. This is why servers often use "threads" to handle multiple clients.

---
