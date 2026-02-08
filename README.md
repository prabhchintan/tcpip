# TCP/IP Socket Programming in C

A cross-platform (macOS, Linux, Windows) implementation of a TCP client and server in C, designed for learning the fundamentals of socket programming.

## Overview

This repository demonstrates the core concepts of TCP/IP communication using the standard Socket API. It includes:

1. **`tcp_client.c`**: Connects to a server, sends an HTTP request, and prints the response.
2. **`tcp_server.c`**: Binds to a port, listens for connections, and handles incoming requests.
3. **`CONCEPTS.md`**: Technical explanation of the TCP 3-way handshake and packet flow.

## Why C?

Writing network code in C exposes how the operating system handles connections, including memory management, byte ordering, and the specific socket system calls (`socket`, `bind`, `connect`, `accept`) that are abstracted away in higher-level languages.

## Usage

### 1. Compile
```bash
make
# or:
# gcc -o tcp_client tcp_client.c
# gcc -o tcp_server tcp_server.c
```

### 2. Run Server
```bash
./tcp_server 8080
```

### 3. Run Client
In a separate terminal:
```bash
./tcp_client 127.0.0.1 8080
```

## Experiments

**1. Telnet (Raw TCP)**
Use `telnet` to act as a raw TCP client, allowing you to manually type the HTTP protocol.
```bash
telnet 127.0.0.1 8080
# Type "GET / HTTP/1.1" and press Enter twice.
# Observe the raw HTTP response from the server.
```

**2. Web Browser (HTTP)**
Open `http://127.0.0.1:8080`.
- The browser acts as a complex TCP client.
- Right-click "Inspect" -> "Network" to visualize the request/response headers.

**3. Public Web Server**
Connect your client to a real-world server.
```bash
./tcp_client 93.184.216.34 80 /
# Connects to example.com.
# Observe the detailed HTTP headers returned by a production server.
```

## License
CC0 1.0 Universal (Public Domain).
