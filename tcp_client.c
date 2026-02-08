/*
 * ============================================================================
 * TCP Client
 * ============================================================================
 *
 * A simple TCP client that connects to a server and sends/receives data.
 * Compatible with macOS, Linux, and Windows.
 *
 * Operations:
 * 1. Create socket
 * 2. Connect to server
 * 3. Send data
 * 4. Receive data
 * 5. Close connection
 * 
 * HOW TO RUN:
 * -----------
 * 1. Compile:   make                (or: gcc -o tcp_client tcp_client.c)
 * 2. Start a test server:           python3 -m http.server 8080
 * 3. Run:       ./tcp_client 127.0.0.1 8080
 * 
 * ============================================================================
 * 
 * PROTOCOL OVERVIEW
 * -----------------
 * 
 * Network communication flows through layers:
 * 
 *    Application: "GET /index.html"
 *         |
 *         v
 *    +----------+
 *    |   TCP    |  Transport Layer (Reliability, Ordering)
 *    +----------+
 *         |
 *         v
 *    +----------+
 *    |    IP    |  Network Layer (Routing, Addressing)
 *    +----------+
 *         |
 *         v
 *    +----------+
 *    | Ethernet |  Link Layer (Physical Transmission)
 *    +----------+
 * 
 * The operating system kernel manages the TCP/IP stack.
 * The Socket API provides the interface for user-space applications.
 * 
 * ============================================================================
 * License: Public Domain
 * ============================================================================
 */


/*
 * ============================================================================
 * SECTION 1: HEADER FILES
 * ============================================================================
 * 
 * #include brings in code that someone else wrote.
 * Think of it like importing a library in Python.
 */

#include <stdio.h>      /* For printf() - printing text to screen */
#include <stdlib.h>     /* For atoi() - converting text to numbers */
#include <string.h>     /* For memset(), strlen() - working with text/memory */

/*
 * PLATFORM COMPATIBILITY
 * ----------------------
 * The code below handles the differences between Windows and macOS/Linux.
 * - Windows uses "Winsock" (winsock2.h)
 * - macOS/Linux use standard "BSD Sockets" (sys/socket.h)
 */

#ifdef _WIN32
    /* ---- WINDOWS ---- */
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    
    typedef SOCKET socket_t;
    #define CLOSE_SOCKET closesocket
    #define INVALID_SOCKET_VALUE INVALID_SOCKET
#else
    /* ---- macOS and Linux ---- */
    #include <unistd.h>         /* For close() */
    #include <sys/socket.h>     /* For socket(), connect(), send(), recv() */
    #include <netinet/in.h>     /* For sockaddr_in (address structure) */
    #include <arpa/inet.h>      /* For inet_pton() (IP address conversion) */
    
    typedef int socket_t;
    #define INVALID_SOCKET_VALUE (-1)
    #define CLOSE_SOCKET close
#endif


/*
 * ============================================================================
 * SECTION 2: CONSTANTS
 * ============================================================================
 * 
 * Constants are values that never change. Using names instead of numbers
 * makes code easier to read and modify.
 */

/*
 * BUFFER_SIZE: How much memory to use for receiving data.
 * 4096 bytes = 4 KB, enough for typical web pages.
 */
#define BUFFER_SIZE 4096


/*
 * ============================================================================
 * SECTION 3: HELPER FUNCTIONS
 * ============================================================================
 * 
 * Small functions that do one specific job. Breaking code into small
 * functions makes it easier to understand and debug.
 */

/*
 * print_error()
 * -------------
 * Prints an error message. Different on Windows vs macOS/Linux.
 * 
 * Why? Windows and Unix store error information differently.
 * This function hides that complexity.
 */
void print_error(const char *message) {
#ifdef _WIN32
    int error_code = WSAGetLastError();
    fprintf(stderr, "ERROR: %s (code: %d)\n", message, error_code);
#else
    perror(message);  /* perror = "print error" */
#endif
}

/*
 * initialize_networking()
 * -----------------------
 * Sets up networking. Only needed on Windows.
 * macOS/Linux don't need this step.
 */
int initialize_networking(void) {
#ifdef _WIN32
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        fprintf(stderr, "ERROR: Failed to initialize Windows networking\n");
        return -1;
    }
    printf("[+] Windows networking initialized\n");
#endif
    return 0;  /* 0 = success */
}

/*
 * cleanup_networking()
 * --------------------
 * Cleans up networking. Only needed on Windows.
 */
void cleanup_networking(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}


/*
 * ============================================================================
 * SECTION 4: THE MAIN TCP FUNCTIONS
 * ============================================================================
 * 
 * These functions implement the core TCP client operations:
 * 
 *   CREATE  -->  CONNECT  -->  SEND  -->  RECEIVE  -->  CLOSE
 *     |            |            |            |            |
 *   socket()   connect()     send()       recv()      close()
 */

/*
 * create_socket()
 * ---------------
 * Creates a new TCP socket.
 * 
 * Think of a socket like a telephone:
 * - You need a phone before you can make a call
 * - The socket is your "phone" for network communication
 * 
 * Returns: A socket "handle" (a number that identifies your socket)
 *          or INVALID_SOCKET_VALUE if something went wrong
 */
socket_t create_socket(void) {
    socket_t sock;
    
    /*
     * socket() creates a new socket.
     * 
     * Parameters:
     *   AF_INET     = Use IPv4 (the most common internet protocol)
     *   SOCK_STREAM = Use TCP (reliable, ordered delivery)
     *   0           = Let the OS pick the protocol (it will pick TCP)
     */
    sock = socket(AF_INET, SOCK_STREAM, 0);
    
    if (sock == INVALID_SOCKET_VALUE) {
        print_error("socket() failed");
        return INVALID_SOCKET_VALUE;
    }
    
    return sock;
}

/*
 * connect_to_server()
 * -------------------
 * Connects to a server at the given IP address and port.
 * 
 * This is like dialing a phone number and waiting for someone to pick up.
 * 
 * Behind the scenes, this performs the "TCP three-way handshake":
 * 
 *     You                        Server
 *      |                           |
 *      |--- "Hi, can we talk?" --->|  (SYN)
 *      |                           |
 *      |<-- "Sure, let's talk" ----|  (SYN-ACK)
 *      |                           |
 *      |--- "Great, starting!" --->|  (ACK)
 *      |                           |
 *      |===== CONNECTED ===========|
 * 
 * Parameters:
 *   sock     - The socket to use (from create_socket)
 *   ip_addr  - The server's IP address as text (e.g., "127.0.0.1")
 *   port     - The port number (e.g., 80 for HTTP, 8080 for testing)
 * 
 * Returns: 0 on success, -1 on failure
 */
int connect_to_server(socket_t sock, const char *ip_addr, int port) {
    struct sockaddr_in server_address;
    
    /*
     * We need to fill in a "sockaddr_in" structure that describes
     * where we want to connect.
     * 
     * Think of it like filling out an envelope with:
     *   - The type of address (IPv4)
     *   - The port number (like an apartment number)
     *   - The IP address (like a street address)
     */
    
    /* Clear the structure (fill with zeros) */
    memset(&server_address, 0, sizeof(server_address));
    
    /* Use IPv4 addresses */
    server_address.sin_family = AF_INET;
    
    /*
     * Set the port number.
     * 
     * htons() = "Host TO Network Short"
     * 
     * Networks expect numbers in "big-endian" format (most significant
     * byte first). Your computer might use "little-endian" format.
     * htons() converts your number to the network format.
     */
    server_address.sin_port = htons(port);
    
    /*
     * Set the IP address.
     * 
     * inet_pton() = "Internet Presentation TO Network"
     * 
     * Converts the text IP "127.0.0.1" into the binary format
     * that the network code needs.
     */
    if (inet_pton(AF_INET, ip_addr, &server_address.sin_addr) <= 0) {
        fprintf(stderr, "ERROR: Invalid IP address: %s\n", ip_addr);
        fprintf(stderr, "       Use an IP address like 127.0.0.1, not a hostname\n");
        return -1;
    }
    
    /*
     * connect() tries to connect to the server.
     * 
     * This function "blocks" - it waits until either:
     *   - The connection succeeds, OR
     *   - The connection fails (timeout, refused, etc.)
     */
    if (connect(sock, (struct sockaddr *)&server_address, 
                sizeof(server_address)) < 0) {
        print_error("connect() failed");
        return -1;
    }
    
    return 0;  /* 0 = success */
}

/*
 * send_all()
 * ----------
 * Sends ALL the data, handling partial sends.
 * 
 * send() does not guarantee sending all data in a single call.
 * This function loops to ensure all requested bytes are transmitted.
 * 
 * Essential for handling large data transfers or network congestion.
 * 
 * This function loops until ALL data is sent.
 * 
 * Parameters:
 *   sock   - Connected socket
 *   data   - Pointer to the data to send
 *   length - How many bytes to send
 * 
 * Returns: Total bytes sent, or -1 on error
 */
int send_all(socket_t sock, const char *data, int length) {
    int total_sent = 0;      /* How much we've sent so far */
    int bytes_left = length; /* How much is left to send */
    int n;
    
    while (total_sent < length) {
        /* Try to send the remaining data */
        n = send(sock, data + total_sent, bytes_left, 0);
        
        if (n < 0) {
            print_error("send() failed");
            return -1;
        }
        
        total_sent += n;
        bytes_left -= n;
    }
    
    return total_sent;
}

/*
 * receive_data()
 * --------------
 * Receives data from the connected server.
 * 
 * This function "blocks" - it waits until:
 *   - Data arrives, OR
 *   - The connection is closed, OR
 *   - An error occurs
 * 
 * Parameters:
 *   sock        - Connected socket
 *   buffer      - Where to store the received data
 *   buffer_size - How big the buffer is
 * 
 * Returns: Number of bytes received,
 *          0 if connection closed,
 *          -1 on error
 */
int receive_data(socket_t sock, char *buffer, int buffer_size) {
    int bytes_received = recv(sock, buffer, buffer_size - 1, 0);
    
    if (bytes_received < 0) {
        print_error("recv() failed");
        return -1;
    }
    
    /* Add a null terminator so we can treat it as a string */
    buffer[bytes_received] = '\0';
    
    return bytes_received;
}

/*
 * close_connection()
 * ------------------
 * Closes the connection and releases the socket.
 * 
 * This sends a "FIN" (finish) packet to the server,
 * letting it know we're done.
 */
void close_connection(socket_t sock) {
    CLOSE_SOCKET(sock);
}


/*
 * ============================================================================
 * SECTION 5: HTTP REQUEST
 * ============================================================================
 * 
 * HTTP (HyperText Transfer Protocol) is how web browsers talk to servers.
 * It's a simple text-based format that runs on top of TCP.
 */

/*
 * build_http_request()
 * --------------------
 * Creates an HTTP GET request. This is what your browser sends when
 * you visit a webpage.
 * 
 * HTTP request format:
 * 
 *   GET /path HTTP/1.1\r\n
 *   Host: example.com\r\n
 *   \r\n
 * 
 * - First line: Method (GET), path (/), and HTTP version
 * - Following lines: Headers (key: value)
 * - Empty line: Marks the end of headers
 * - \r\n: "Carriage return, line feed" - the standard line ending
 * 
 * Returns: Length of the request
 */
int build_http_request(char *buffer, int buf_size, const char *host, const char *path) {
    return snprintf(buffer, buf_size,
        "GET %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "Connection: close\r\n"
        "\r\n",
        path, host);
}


/*
 * ============================================================================
 * SECTION 6: MAIN PROGRAM
 * ============================================================================
 */

int main(int argc, char *argv[]) {
    socket_t sock;
    char send_buf[BUFFER_SIZE];
    char recv_buf[BUFFER_SIZE];
    const char *ip_address;
    int port;
    const char *path;
    int request_len;
    int bytes;
    int total_received = 0;
    
    /* ---- Print welcome message ---- */
    printf("===========================================\n");
    printf("   TCP/IP Client - Learn Socket Programming\n");
    printf("===========================================\n\n");
    
    /* ---- Check command line arguments ---- */
    if (argc < 3) {
        printf("Usage: %s <ip_address> <port> [path]\n\n", argv[0]);
        printf("Examples:\n");
        printf("  %s 127.0.0.1 8080          # Connect to localhost:8080\n", argv[0]);
        printf("  %s 93.184.216.34 80 /      # Connect to example.com\n", argv[0]);
        printf("\nTo test locally:\n");
        printf("  1. In one terminal: python3 -m http.server 8080\n");
        printf("  2. In another:      %s 127.0.0.1 8080\n", argv[0]);
        return 1;
    }
    
    /* Parse arguments */
    ip_address = argv[1];
    port = atoi(argv[2]);         /* atoi = "ASCII to integer" */
    path = (argc >= 4) ? argv[3] : "/";
    
    printf("Connecting to: %s:%d%s\n\n", ip_address, port, path);
    
    /* ---- Step 0: Initialize networking (Windows only) ---- */
    if (initialize_networking() != 0) {
        return 1;
    }
    
    /* ---- Step 1: Create a socket ---- */
    printf("[1] Creating socket...\n");
    sock = create_socket();
    if (sock == INVALID_SOCKET_VALUE) {
        cleanup_networking();
        return 1;
    }
    printf("    Socket created!\n\n");
    
    /* ---- Step 2: Connect to server ---- */
    printf("[2] Connecting to server...\n");
    if (connect_to_server(sock, ip_address, port) != 0) {
        close_connection(sock);
        cleanup_networking();
        return 1;
    }
    printf("    Connected!\n\n");
    
    /* ---- Step 3: Send HTTP request ---- */
    printf("[3] Sending HTTP request...\n");
    request_len = build_http_request(send_buf, BUFFER_SIZE, ip_address, path);
    
    printf("--- REQUEST ---\n%s---------------\n\n", send_buf);
    
    if (send_all(sock, send_buf, request_len) < 0) {
        close_connection(sock);
        cleanup_networking();
        return 1;
    }
    printf("    Sent %d bytes!\n\n", request_len);
    
    /* ---- Step 4: Receive response ---- */
    printf("[4] Receiving response...\n");
    printf("--- RESPONSE ---\n");
    
    while ((bytes = receive_data(sock, recv_buf, BUFFER_SIZE)) > 0) {
        printf("%s", recv_buf);
        total_received += bytes;
    }
    
    printf("\n----------------\n");
    printf("    Received %d bytes total\n\n", total_received);
    
    /* ---- Step 5: Close connection ---- */
    printf("[5] Closing connection...\n");
    close_connection(sock);
    printf("    Done!\n\n");
    
    /* ---- Cleanup ---- */
    cleanup_networking();
    
    printf("===========================================\n");
    printf("   Program completed successfully!\n");
    printf("===========================================\n");
    
    return 0;
}
