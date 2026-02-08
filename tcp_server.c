/*
 * ============================================================================
 * TCP Server
 * ============================================================================
 *
 * A simple TCP server that binds to a port and handles client connections.
 * Compatible with macOS, Linux, and Windows.
 *
 * Operations:
 * 1. Create socket & bind to port
 * 2. Listen for connections
 * 3. Accept incoming client
 * 4. Receive & Process data
 * 5. Send response
 * 6. Close connection
 * 
 * HOW TO USE:
 * -----------
 * Terminal 1:  ./tcp_server 8080
 * Terminal 2:  ./tcp_client 127.0.0.1 8080
 * 
 * ============================================================================
 * 
 * ARCHITECTURE CLARIFICATION:
 * ---------------------------
 * 
 *   CLIENT                          SERVER
 *   ------                          ------
 *   socket()                        socket()
 *      |                               |
 *      |                            bind()     <-- Claims a port number
 *      |                               |
 *      |                            listen()   <-- Starts accepting connections
 *      |                               |
 *   connect() -------- SYN -------> accept()   <-- Blocks until client connects
 *             <----- SYN-ACK ------
 *             -------- ACK ------->
 *      |                               |
 *   send()/recv()  <=========>   recv()/send()
 *      |                               |
 *   close()                         close()
 * 
 * ============================================================================
 * License: Public Domain
 * ============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef SOCKET socket_t;
    #define CLOSE_SOCKET closesocket
    #define INVALID_SOCKET_VALUE INVALID_SOCKET
#else
    #include <unistd.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    typedef int socket_t;
    #define INVALID_SOCKET_VALUE (-1)
    #define CLOSE_SOCKET close
#endif

#define BUFFER_SIZE 4096


/* ============================================================================
 * HELPER FUNCTIONS (same as client)
 * ============================================================================
 */

void print_error(const char *message) {
#ifdef _WIN32
    fprintf(stderr, "ERROR: %s (code: %d)\n", message, WSAGetLastError());
#else
    perror(message);
#endif
}

int initialize_networking(void) {
#ifdef _WIN32
    WSADATA wsa_data;
    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0) {
        fprintf(stderr, "ERROR: Failed to initialize Windows networking\n");
        return -1;
    }
#endif
    return 0;
}

void cleanup_networking(void) {
#ifdef _WIN32
    WSACleanup();
#endif
}


/* ============================================================================
 * SERVER-SPECIFIC FUNCTIONS
 * ============================================================================
 * These are the functions that make a SERVER different from a client.
 */

/*
 * create_server_socket()
 * ----------------------
 * Creates a socket and binds it to a port.
 * 
 * "Binding" means claiming a port number. Only one program can bind
 * to a specific port at a time. This is why you get "Address already
 * in use" errors if you try to run two servers on the same port.
 * 
 * Parameters:
 *   port - The port number to listen on (e.g., 8080)
 * 
 * Returns: The server socket, or INVALID_SOCKET_VALUE on error
 */
socket_t create_server_socket(int port) {
    socket_t server_sock;
    struct sockaddr_in server_addr;
    int opt = 1;
    
    /* Create socket (same as client) */
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock == INVALID_SOCKET_VALUE) {
        print_error("socket() failed");
        return INVALID_SOCKET_VALUE;
    }
    
    /*
     * SO_REUSEADDR: Allow reusing the port immediately after the server stops.
     * 
     * Without this, you'd have to wait ~60 seconds after stopping the server
     * before you could start it again on the same port. This is because TCP
     * keeps the port in a "TIME_WAIT" state to handle any stray packets.
     * 
     * For development/learning, we always want this enabled.
     */
    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, 
                   (const char*)&opt, sizeof(opt)) < 0) {
        print_error("setsockopt() failed");
        CLOSE_SOCKET(server_sock);
        return INVALID_SOCKET_VALUE;
    }
    
    /* Set up the address structure */
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    
    /*
     * INADDR_ANY means "listen on all network interfaces"
     * 
     * Your computer might have multiple network interfaces:
     * - 127.0.0.1 (loopback - talking to yourself)
     * - 192.168.1.x (local network)
     * - etc.
     * 
     * INADDR_ANY listens on ALL of them, so clients can connect
     * from anywhere.
     */
    server_addr.sin_addr.s_addr = INADDR_ANY;
    
    /*
     * bind() claims the port for this socket.
     * 
     * After this, no other program can use this port until we close
     * our socket (or crash, in which case the OS cleans up).
     */
    if (bind(server_sock, (struct sockaddr *)&server_addr, 
             sizeof(server_addr)) < 0) {
        print_error("bind() failed - is another server using this port?");
        CLOSE_SOCKET(server_sock);
        return INVALID_SOCKET_VALUE;
    }
    
    return server_sock;
}

/*
 * start_listening()
 * -----------------
 * Tells the OS we're ready to accept connections.
 * 
 * The "backlog" parameter is the "waiting room" size.
 * If 5 clients try to connect at the exact same time, the OS will
 * queue them up. The 6th one gets rejected.
 * 
 * Returns: 0 on success, -1 on error
 */
int start_listening(socket_t server_sock, int backlog) {
    if (listen(server_sock, backlog) < 0) {
        print_error("listen() failed");
        return -1;
    }
    return 0;
}

/*
 * accept_connection()
 * -------------------
 * Waits for a client to connect, then returns a NEW socket for
 * talking to that specific client.
 * 
 * The original server socket remains in the listening state.
 * Each accepted connection yields a new file descriptor.
 * 
 *   Server Socket          Client Sockets
 *   (Listening)            (Connection-specific)
 *        |                     
 *        |--- accept() ---> client_sock_1
 *        |--- accept() ---> client_sock_2
 *        |--- accept() ---> client_sock_3
 * 
 * Parameters:
 *   server_sock     - The listening socket
 *   client_ip       - Buffer to store the client's IP address
 *   client_ip_size  - Size of the buffer
 * 
 * Returns: A new socket for the client, or INVALID_SOCKET_VALUE
 */
socket_t accept_connection(socket_t server_sock, char *client_ip, int client_ip_size) {
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);
    socket_t client_sock;
    
    /*
     * accept() blocks (waits) until a client connects.
     * 
     * When a client calls connect(), this function returns with
     * a NEW socket specifically for that client.
     */
    client_sock = accept(server_sock, (struct sockaddr *)&client_addr, &addr_len);
    
    if (client_sock == INVALID_SOCKET_VALUE) {
        print_error("accept() failed");
        return INVALID_SOCKET_VALUE;
    }
    
    /* Convert client's IP to a readable string */
    inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, client_ip_size);
    
    return client_sock;
}


/* ============================================================================
 * SEND/RECEIVE (with robust partial-send handling)
 * ============================================================================
 */

/*
 * send_all()
 * ----------
 * Sends ALL the data, even if it takes multiple send() calls.
 * 
 * WHY THIS MATTERS:
 * send() doesn't guarantee it will send all your data at once!
 * It might send only part of it. This is especially common with
 * large amounts of data.
 * 
 * Example:
 *   You want to send 1000 bytes
 *   First send() only sends 700 bytes
 *   You need to send the remaining 300 bytes
 * 
 * Returns: Total bytes sent, or -1 on error
 */
int send_all(socket_t sock, const char *data, int length) {
    int total_sent = 0;     /* How many bytes we've sent so far */
    int bytes_left = length; /* How many we still need to send */
    int n;
    
    while (total_sent < length) {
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
 * Receives data into a buffer.
 */
int receive_data(socket_t sock, char *buffer, int buffer_size) {
    int bytes_received = recv(sock, buffer, buffer_size - 1, 0);
    
    if (bytes_received < 0) {
        print_error("recv() failed");
        return -1;
    }
    
    buffer[bytes_received] = '\0';
    return bytes_received;
}


/* ============================================================================
 * BUILD HTTP RESPONSE
 * ============================================================================
 */

/*
 * build_http_response()
 * ---------------------
 * Creates a simple HTTP response. This is what web servers send back
 * when you visit a webpage.
 */
int build_http_response(char *buffer, int buf_size, const char *body) {
    int body_len = strlen(body);
    
    return snprintf(buffer, buf_size,
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: text/html\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        body_len, body);
}


/* ============================================================================
 * MAIN
 * ============================================================================
 */

int main(int argc, char *argv[]) {
    socket_t server_sock, client_sock;
    char recv_buf[BUFFER_SIZE];
    char send_buf[BUFFER_SIZE];
    char client_ip[64];
    int port;
    int bytes;
    
    /* HTML response we'll send to clients */
    const char *html_body = 
        "<!DOCTYPE html>\n"
        "<html>\n"
        "<head><title>TCP/IP Tutorial Server</title></head>\n"
        "<body>\n"
        "<h1>Hello from your TCP Server!</h1>\n"
        "<p>If you're seeing this, your TCP connection worked perfectly.</p>\n"
        "<p>This response traveled through:</p>\n"
        "<ol>\n"
        "<li>Your server's send() call</li>\n"
        "<li>TCP (broke it into segments, added checksums)</li>\n"
        "<li>IP (added addressing, found a route)</li>\n"
        "<li>Your network interface (sent the actual bits)</li>\n"
        "<li>...and back up the stack on the client side!</li>\n"
        "</ol>\n"
        "</body>\n"
        "</html>\n";
    
    /* ---- Banner ---- */
    printf("===========================================\n");
    printf("   TCP/IP Server - Learn Socket Programming\n");
    printf("===========================================\n\n");
    
    /* ---- Parse arguments ---- */
    if (argc < 2) {
        printf("Usage: %s <port>\n\n", argv[0]);
        printf("Example:\n");
        printf("  %s 8080\n\n", argv[0]);
        printf("Then in another terminal:\n");
        printf("  ./tcp_client 127.0.0.1 8080\n");
        printf("  OR open http://127.0.0.1:8080 in a browser\n");
        return 1;
    }
    
    port = atoi(argv[1]);
    printf("Starting server on port %d...\n\n", port);
    
    /* ---- Initialize ---- */
    if (initialize_networking() != 0) {
        return 1;
    }
    
    /* ---- Step 1: Create and bind socket ---- */
    printf("[1] Creating server socket and binding to port %d...\n", port);
    server_sock = create_server_socket(port);
    if (server_sock == INVALID_SOCKET_VALUE) {
        cleanup_networking();
        return 1;
    }
    printf("    Bound to port %d!\n\n", port);
    
    /* ---- Step 2: Start listening ---- */
    printf("[2] Starting to listen for connections...\n");
    if (start_listening(server_sock, 5) != 0) {
        CLOSE_SOCKET(server_sock);
        cleanup_networking();
        return 1;
    }
    printf("    Listening! Waiting for clients...\n\n");
    
    /* ---- Main server loop ---- */
    printf("===========================================\n");
    printf("   Server is running! Press Ctrl+C to stop\n");
    printf("===========================================\n\n");
    
    while (1) {
        /* ---- Step 3: Accept a connection ---- */
        printf("[3] Waiting for a client to connect...\n");
        client_sock = accept_connection(server_sock, client_ip, sizeof(client_ip));
        if (client_sock == INVALID_SOCKET_VALUE) {
            continue;  /* Try again */
        }
        printf("    Client connected from %s!\n\n", client_ip);
        
        /* ---- Step 4: Receive request ---- */
        printf("[4] Receiving data from client...\n");
        bytes = receive_data(client_sock, recv_buf, BUFFER_SIZE);
        if (bytes > 0) {
            printf("--- RECEIVED %d BYTES ---\n", bytes);
            /* Only print first few lines to avoid flooding the screen */
            char *first_lines = recv_buf;
            int lines = 0;
            for (int i = 0; i < bytes && lines < 5; i++) {
                if (recv_buf[i] == '\n') lines++;
            }
            printf("%.500s", first_lines);  /* Print up to 500 chars */
            if (bytes > 500) printf("\n... (truncated)");
            printf("\n-------------------------\n\n");
            
            /* 
             * Implementation Note:
             * Production servers must loop receive_data() until the end of 
             * HTTP headers ("\r\n\r\n") is detected. This example assumes
             * the request arrives in a single packet.
             */
        }
        
        /* ---- Step 5: Send response ---- */
        printf("[5] Sending HTTP response...\n");
        int response_len = build_http_response(send_buf, BUFFER_SIZE, html_body);
        if (send_all(client_sock, send_buf, response_len) > 0) {
            printf("    Sent %d bytes!\n\n", response_len);
        }
        
        /* ---- Step 6: Close client connection ---- */
        printf("[6] Closing client connection...\n");
        CLOSE_SOCKET(client_sock);
        printf("    Done! Ready for next client.\n\n");
        printf("-------------------------------------------\n\n");
    }
    
    /* This won't be reached unless we add signal handling */
    CLOSE_SOCKET(server_sock);
    cleanup_networking();
    
    return 0;
}
