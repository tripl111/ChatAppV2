/*
 * Chat Server - Console Application
 * Handles multiple clients using threads
 * Broadcasts messages to all connected clients
 */

#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "Ws2_32.lib")

#include "../common/protocol.h"

// Client structure
typedef struct {
    SOCKET socket;
    char username[USERNAME_LEN];
    int active;
} Client;

// Global variables
Client clients[MAX_CLIENTS];
int client_count = 0;
CRITICAL_SECTION clients_cs;

// Function prototypes
void init_clients(void);
int add_client(SOCKET socket, const char* username);
void remove_client(SOCKET socket);
void broadcast_message(const char* message, SOCKET exclude_socket);
void broadcast_userlist(void);
void send_userlist(SOCKET socket);
void get_timestamp(char* buffer, size_t size);
DWORD WINAPI handle_client(LPVOID arg);
void log_message(const char* format, ...);

int main(void) {
    WSADATA wsaData;
    SOCKET server_socket, client_socket;
    struct sockaddr_in server_addr, client_addr;
    int client_addr_len = sizeof(client_addr);
    
    // Initialize console
    SetConsoleTitle("Chat Server");
    log_message("========================================");
    log_message("         CHAT SERVER STARTED");
    log_message("========================================");
    
    // Initialize critical section
    InitializeCriticalSection(&clients_cs);
    init_clients();
    
    // Initialize Winsock
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        log_message("[ERROR] WSAStartup failed: %d", WSAGetLastError());
        return 1;
    }
    log_message("[INFO] Winsock initialized");
    
    // Create socket
    server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server_socket == INVALID_SOCKET) {
        log_message("[ERROR] Socket creation failed: %d", WSAGetLastError());
        WSACleanup();
        return 1;
    }
    log_message("[INFO] Server socket created");
    
    // Allow socket reuse
    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));
    
    // Setup server address
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(SERVER_PORT);
    
    // Bind socket
    if (bind(server_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        log_message("[ERROR] Bind failed: %d", WSAGetLastError());
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }
    log_message("[INFO] Socket bound to port %d", SERVER_PORT);
    
    // Listen for connections
    if (listen(server_socket, MAX_CLIENTS) == SOCKET_ERROR) {
        log_message("[ERROR] Listen failed: %d", WSAGetLastError());
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }
    log_message("[INFO] Server listening on port %d...", SERVER_PORT);
    log_message("----------------------------------------");
    
    // Accept clients loop
    while (1) {
        client_socket = accept(server_socket, (struct sockaddr*)&client_addr, &client_addr_len);
        
        if (client_socket == INVALID_SOCKET) {
            log_message("[ERROR] Accept failed: %d", WSAGetLastError());
            continue;
        }
        
        // Get client IP
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
        log_message("[CONNECT] New connection from %s", client_ip);
        
        // Check if server is full
        if (client_count >= MAX_CLIENTS) {
            log_message("[WARN] Server full, rejecting connection");
            const char* msg = "[Server]: Server is full. Try again later.\n";
            send(client_socket, msg, (int)strlen(msg), 0);
            closesocket(client_socket);
            continue;
        }
        
        // Create thread to handle client
        HANDLE thread = CreateThread(NULL, 0, handle_client, (LPVOID)client_socket, 0, NULL);
        if (thread == NULL) {
            log_message("[ERROR] Failed to create thread");
            closesocket(client_socket);
            continue;
        }
        CloseHandle(thread);
    }
    
    // Cleanup (unreachable in this simple version)
    DeleteCriticalSection(&clients_cs);
    closesocket(server_socket);
    WSACleanup();
    return 0;
}

// Initialize client array
void init_clients(void) {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].socket = INVALID_SOCKET;
        clients[i].username[0] = '\0';
        clients[i].active = 0;
    }
}

// Add a new client
int add_client(SOCKET socket, const char* username) {
    int result = -1;
    EnterCriticalSection(&clients_cs);
    
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!clients[i].active) {
            clients[i].socket = socket;
            strncpy(clients[i].username, username, USERNAME_LEN - 1);
            clients[i].username[USERNAME_LEN - 1] = '\0';
            clients[i].active = 1;
            client_count++;
            result = i;
            break;
        }
    }
    
    LeaveCriticalSection(&clients_cs);
    return result;
}

// Remove a client
void remove_client(SOCKET socket) {
    EnterCriticalSection(&clients_cs);
    
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].socket == socket && clients[i].active) {
            clients[i].socket = INVALID_SOCKET;
            clients[i].username[0] = '\0';
            clients[i].active = 0;
            client_count--;
            break;
        }
    }
    
    LeaveCriticalSection(&clients_cs);
}

// Broadcast message to all clients except one
void broadcast_message(const char* message, SOCKET exclude_socket) {
    EnterCriticalSection(&clients_cs);
    
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active && clients[i].socket != exclude_socket) {
            send(clients[i].socket, message, (int)strlen(message), 0);
        }
    }
    
    LeaveCriticalSection(&clients_cs);
}

// Get current timestamp in HH:MM format
void get_timestamp(char* buffer, size_t size) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    snprintf(buffer, size, "%02d:%02d", st.wHour, st.wMinute);
}

// Build and send user list to a specific client
void send_userlist(SOCKET socket) {
    char userlist[BUFFER_SIZE];
    int offset = snprintf(userlist, sizeof(userlist), "%s", USERLIST_PREFIX);
    
    EnterCriticalSection(&clients_cs);
    int first = 1;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active) {
            if (!first) {
                offset += snprintf(userlist + offset, sizeof(userlist) - offset, ",");
            }
            offset += snprintf(userlist + offset, sizeof(userlist) - offset, "%s", clients[i].username);
            first = 0;
        }
    }
    LeaveCriticalSection(&clients_cs);
    
    strcat(userlist, "\n");
    send(socket, userlist, (int)strlen(userlist), 0);
}

// Broadcast user list to all connected clients
void broadcast_userlist(void) {
    char userlist[BUFFER_SIZE];
    int offset = snprintf(userlist, sizeof(userlist), "%s", USERLIST_PREFIX);
    
    EnterCriticalSection(&clients_cs);
    int first = 1;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].active) {
            if (!first) {
                offset += snprintf(userlist + offset, sizeof(userlist) - offset, ",");
            }
            offset += snprintf(userlist + offset, sizeof(userlist) - offset, "%s", clients[i].username);
            first = 0;
        }
    }
    LeaveCriticalSection(&clients_cs);
    
    strcat(userlist, "\n");
    broadcast_message(userlist, INVALID_SOCKET);
}

// Get username by socket
const char* get_username(SOCKET socket) {
    static char unknown[] = "Unknown";
    
    EnterCriticalSection(&clients_cs);
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].socket == socket && clients[i].active) {
            LeaveCriticalSection(&clients_cs);
            return clients[i].username;
        }
    }
    LeaveCriticalSection(&clients_cs);
    return unknown;
}

// Handle client thread
DWORD WINAPI handle_client(LPVOID arg) {
    SOCKET client_socket = (SOCKET)arg;
    char buffer[BUFFER_SIZE];
    char message[BUFFER_SIZE + USERNAME_LEN + 32];
    char timestamp[8];
    int bytes_received;
    char username[USERNAME_LEN] = "Anonymous";
    
    // Receive username (first message from client)
    bytes_received = recv(client_socket, buffer, BUFFER_SIZE - 1, 0);
    if (bytes_received > 0) {
        buffer[bytes_received] = '\0';
        // Remove newline if present
        char* newline = strchr(buffer, '\n');
        if (newline) *newline = '\0';
        newline = strchr(buffer, '\r');
        if (newline) *newline = '\0';
        
        strncpy(username, buffer, USERNAME_LEN - 1);
        username[USERNAME_LEN - 1] = '\0';
    }
    
    // Add client to list
    if (add_client(client_socket, username) < 0) {
        const char* msg = "[Server]: Failed to join. Server error.\n";
        send(client_socket, msg, (int)strlen(msg), 0);
        closesocket(client_socket);
        return 0;
    }
    
    log_message("[JOIN] %s has joined the chat", username);
    
    // Broadcast join message with timestamp
    get_timestamp(timestamp, sizeof(timestamp));
    snprintf(message, sizeof(message), "[%s] [Server]: %s has joined the chat\n", timestamp, username);
    broadcast_message(message, INVALID_SOCKET);
    
    // Broadcast updated user list to all clients
    broadcast_userlist();
    
    // Send welcome message to the client
    get_timestamp(timestamp, sizeof(timestamp));
    snprintf(message, sizeof(message), "[%s] [Server]: Welcome to the chat!\n", timestamp);
    send(client_socket, message, (int)strlen(message), 0);
    
    // Receive messages loop
    while ((bytes_received = recv(client_socket, buffer, BUFFER_SIZE - 1, 0)) > 0) {
        buffer[bytes_received] = '\0';
        
        // Remove trailing newline/carriage return
        char* newline = strchr(buffer, '\n');
        if (newline) *newline = '\0';
        newline = strchr(buffer, '\r');
        if (newline) *newline = '\0';
        
        // Skip empty messages
        if (strlen(buffer) == 0) continue;
        
        // Check for quit command
        if (strcmp(buffer, "/quit") == 0) {
            break;
        }
        
        // Format and broadcast message with timestamp (exclude sender - they already see it locally)
        get_timestamp(timestamp, sizeof(timestamp));
        log_message("[MSG] %s: %s", username, buffer);
        snprintf(message, sizeof(message), "[%s] [%s]: %s\n", timestamp, username, buffer);
        broadcast_message(message, client_socket);
    }
    
    // Client disconnected
    log_message("[LEAVE] %s has left the chat", username);
    
    // Remove client first, then broadcast
    remove_client(client_socket);
    
    // Broadcast leave message with timestamp
    get_timestamp(timestamp, sizeof(timestamp));
    snprintf(message, sizeof(message), "[%s] [Server]: %s has left the chat\n", timestamp, username);
    broadcast_message(message, INVALID_SOCKET);
    
    // Broadcast updated user list
    broadcast_userlist();
    
    closesocket(client_socket);
    return 0;
}

// Log message with timestamp
void log_message(const char* format, ...) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    
    printf("[%02d:%02d:%02d] ", st.wHour, st.wMinute, st.wSecond);
    
    va_list args;
    va_start(args, format);
    vprintf(format, args);
    va_end(args);
    
    printf("\n");
    fflush(stdout);
}
