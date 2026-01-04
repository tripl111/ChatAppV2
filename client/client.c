/*
 * Chat Client - Win32 GUI Application
 * Connects to chat server and provides graphical interface
 */

#define WIN32_LEAN_AND_MEAN
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "Comctl32.lib")

#include "../common/protocol.h"

// Window dimensions
#define WINDOW_WIDTH    750
#define WINDOW_HEIGHT   500

// Control IDs
#define ID_CHAT_DISPLAY 101
#define ID_INPUT_FIELD  102
#define ID_SEND_BUTTON  103
#define ID_CONNECT_BTN  104
#define ID_IP_INPUT     105
#define ID_USER_INPUT   106
#define ID_USER_LIST    107

// Custom window messages
#define WM_SOCKET       (WM_USER + 1)

// Global variables
HWND hMainWnd;
HWND hChatDisplay;
HWND hInputField;
HWND hSendButton;
HWND hConnectButton;
HWND hIpInput;
HWND hUserInput;
HWND hStatusLabel;
HWND hUserList;
HWND hUserListLabel;

SOCKET client_socket = INVALID_SOCKET;
char username[USERNAME_LEN] = "User";
BOOL connected = FALSE;

HFONT hFont;
HBRUSH hBackBrush;

// Function prototypes
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK InputSubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
void CreateControls(HWND hwnd);
void AppendChat(const char* text);
void SendMessage_Chat(void);
BOOL ConnectToServer(const char* ip, int port);
void Disconnect(void);
void UpdateConnectionStatus(BOOL isConnected);
void HandleSocketMessage(WPARAM wParam, LPARAM lParam);
void GetTimestamp(char* buffer, size_t size);
void UpdateUserList(const char* userlist);
void ClearUserList(void);

// Entry point
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    WSADATA wsaData;
    
    // Initialize Winsock
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        MessageBox(NULL, "Failed to initialize Winsock", "Error", MB_ICONERROR);
        return 1;
    }
    
    // Register window class
    WNDCLASSEX wc = {0};
    wc.cbSize = sizeof(WNDCLASSEX);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = "ChatClientClass";
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hIconSm = LoadIcon(NULL, IDI_APPLICATION);
    
    if (!RegisterClassEx(&wc)) {
        MessageBox(NULL, "Window registration failed", "Error", MB_ICONERROR);
        WSACleanup();
        return 1;
    }
    
    // Calculate center position for window
    int screenWidth = GetSystemMetrics(SM_CXSCREEN);
    int screenHeight = GetSystemMetrics(SM_CYSCREEN);
    int posX = (screenWidth - WINDOW_WIDTH) / 2;
    int posY = (screenHeight - WINDOW_HEIGHT) / 2;
    
    // Create main window (centered on screen)
    hMainWnd = CreateWindowEx(
        0,
        "ChatClientClass",
        "Chat Application",
        WS_OVERLAPPEDWINDOW,
        posX, posY,
        WINDOW_WIDTH, WINDOW_HEIGHT,
        NULL, NULL, hInstance, NULL
    );
    
    if (!hMainWnd) {
        MessageBox(NULL, "Window creation failed", "Error", MB_ICONERROR);
        WSACleanup();
        return 1;
    }
    
    ShowWindow(hMainWnd, nCmdShow);
    UpdateWindow(hMainWnd);
    
    // Message loop
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    // Cleanup
    if (hFont) DeleteObject(hFont);
    if (hBackBrush) DeleteObject(hBackBrush);
    if (client_socket != INVALID_SOCKET) closesocket(client_socket);
    WSACleanup();
    
    return (int)msg.wParam;
}

// Window procedure
LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
        case WM_CREATE:
            CreateControls(hwnd);
            return 0;
            
        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case ID_SEND_BUTTON:
                    if (connected) {
                        SendMessage_Chat();
                    }
                    break;
                    
                case ID_CONNECT_BTN:
                    if (!connected) {
                        char ip[64];
                        GetWindowText(hIpInput, ip, sizeof(ip));
                        GetWindowText(hUserInput, username, sizeof(username));
                        
                        if (strlen(username) == 0) {
                            strcpy(username, "User");
                        }
                        
                        if (strlen(ip) == 0) {
                            strcpy(ip, SERVER_IP);
                        }
                        
                        if (ConnectToServer(ip, SERVER_PORT)) {
                            UpdateConnectionStatus(TRUE);
                            AppendChat("Connected to server!\r\n");
                        } else {
                            MessageBox(hwnd, "Failed to connect to server", "Connection Error", MB_ICONERROR);
                        }
                    } else {
                        Disconnect();
                        UpdateConnectionStatus(FALSE);
                        AppendChat("Disconnected from server.\r\n");
                    }
                    break;
            }
            return 0;
            
        case WM_SOCKET:
            HandleSocketMessage(wParam, lParam);
            return 0;
            
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            SetBkColor(hdc, GetSysColor(COLOR_WINDOW));
            SetTextColor(hdc, GetSysColor(COLOR_WINDOWTEXT));
            return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
        }
        
        case WM_SIZE: {
            int width = LOWORD(lParam);
            int height = HIWORD(lParam);
            int userListWidth = 130;
            int chatWidth = width - userListWidth - 35;
            
            // Resize chat display (leave room for user list)
            MoveWindow(hChatDisplay, 10, 50, chatWidth, height - 110, TRUE);
            
            // User list label
            MoveWindow(hUserListLabel, chatWidth + 20, 50, userListWidth, 20, TRUE);
            
            // User list panel
            MoveWindow(hUserList, chatWidth + 20, 72, userListWidth, height - 132, TRUE);
            
            // Reposition message input
            MoveWindow(hInputField, 10, height - 55, chatWidth - 90, 24, TRUE);
            
            // Reposition send button
            MoveWindow(hSendButton, chatWidth - 75, height - 56, 85, 26, TRUE);
            
            // Reposition status label
            MoveWindow(hStatusLabel, 10, height - 25, 200, 20, TRUE);
            
            // Reposition connect button
            MoveWindow(hConnectButton, width - 90, 9, 80, 24, TRUE);
            
            // Invalidate to prevent rendering artifacts
            InvalidateRect(hwnd, NULL, TRUE);
            
            return 0;
        }
        
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mmi = (MINMAXINFO*)lParam;
            mmi->ptMinTrackSize.x = 600;  // Minimum width
            mmi->ptMinTrackSize.y = 350;  // Minimum height
            return 0;
        }
            
        case WM_DESTROY:
            Disconnect();
            PostQuitMessage(0);
            return 0;
            
        default:
            return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
}

// Subclass procedure for input field (handle Enter key)
LRESULT CALLBACK InputSubclassProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
    if (uMsg == WM_KEYDOWN && wParam == VK_RETURN) {
        if (connected) {
            SendMessage_Chat();
        }
        return 0;
    }
    return DefSubclassProc(hwnd, uMsg, wParam, lParam);
}

// Create all UI controls
void CreateControls(HWND hwnd) {
    // Create font
    hFont = CreateFont(16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
    
    // Connection panel labels
    HWND hLabelIp = CreateWindow("STATIC", "Server IP:",
        WS_CHILD | WS_VISIBLE,
        10, 12, 60, 20, hwnd, NULL, NULL, NULL);
    SendMessage(hLabelIp, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // IP input
    hIpInput = CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", SERVER_IP,
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        75, 10, 100, 22, hwnd, (HMENU)ID_IP_INPUT, NULL, NULL);
    SendMessage(hIpInput, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // Username label
    HWND hLabelUser = CreateWindow("STATIC", "Username:",
        WS_CHILD | WS_VISIBLE,
        185, 12, 65, 20, hwnd, NULL, NULL, NULL);
    SendMessage(hLabelUser, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // Username input
    hUserInput = CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "User",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        255, 10, 80, 22, hwnd, (HMENU)ID_USER_INPUT, NULL, NULL);
    SendMessage(hUserInput, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(hUserInput, EM_SETLIMITTEXT, USERNAME_LEN - 1, 0);
    
    // Connect button
    hConnectButton = CreateWindow("BUTTON", "Connect",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        345, 9, 80, 24, hwnd, (HMENU)ID_CONNECT_BTN, NULL, NULL);
    SendMessage(hConnectButton, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // Separator line (using a static control)
    CreateWindow("STATIC", "",
        WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ,
        10, 42, 600, 2, hwnd, NULL, NULL, NULL);
    
    // Chat display (multiline, read-only)
    hChatDisplay = CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
        10, 50, 465, 250, hwnd, (HMENU)ID_CHAT_DISPLAY, NULL, NULL);
    SendMessage(hChatDisplay, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // User list label
    hUserListLabel = CreateWindow("STATIC", "Online Users:",
        WS_CHILD | WS_VISIBLE,
        485, 50, 120, 20, hwnd, NULL, NULL, NULL);
    SendMessage(hUserListLabel, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // User list (listbox)
    hUserList = CreateWindowEx(WS_EX_CLIENTEDGE, "LISTBOX", "",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOSEL,
        485, 72, 120, 228, hwnd, (HMENU)ID_USER_LIST, NULL, NULL);
    SendMessage(hUserList, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // Message input
    hInputField = CreateWindowEx(WS_EX_CLIENTEDGE, "EDIT", "",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        10, 310, 370, 24, hwnd, (HMENU)ID_INPUT_FIELD, NULL, NULL);
    SendMessage(hInputField, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(hInputField, EM_SETLIMITTEXT, BUFFER_SIZE - 1, 0);
    
    // Subclass input field to handle Enter key
    SetWindowSubclass(hInputField, InputSubclassProc, 0, 0);
    
    // Send button
    hSendButton = CreateWindow("BUTTON", "Send",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_DISABLED,
        390, 309, 85, 26, hwnd, (HMENU)ID_SEND_BUTTON, NULL, NULL);
    SendMessage(hSendButton, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // Status label
    hStatusLabel = CreateWindow("STATIC", "Status: Disconnected",
        WS_CHILD | WS_VISIBLE,
        10, 345, 200, 20, hwnd, NULL, NULL, NULL);
    SendMessage(hStatusLabel, WM_SETFONT, (WPARAM)hFont, TRUE);
    
    // Initial welcome message
    AppendChat("Welcome to Chat Application!\r\n");
    AppendChat("Enter server IP and username, then click Connect.\r\n");
    AppendChat("----------------------------------------\r\n");
}

// Append text to chat display
void AppendChat(const char* text) {
    int len = GetWindowTextLength(hChatDisplay);
    SendMessage(hChatDisplay, EM_SETSEL, len, len);
    SendMessage(hChatDisplay, EM_REPLACESEL, FALSE, (LPARAM)text);
    
    // Scroll to bottom
    SendMessage(hChatDisplay, EM_SCROLLCARET, 0, 0);
}

// Send message to server
void SendMessage_Chat(void) {
    if (client_socket == INVALID_SOCKET || !connected) return;
    
    char buffer[BUFFER_SIZE];
    GetWindowText(hInputField, buffer, sizeof(buffer));
    
    // Skip empty messages
    if (strlen(buffer) == 0) return;
    
    // Send to server
    if (send(client_socket, buffer, (int)strlen(buffer), 0) == SOCKET_ERROR) {
        AppendChat("[Error]: Failed to send message\r\n");
        return;
    }
    
    // Display own message locally with timestamp
    char timestamp[8];
    GetTimestamp(timestamp, sizeof(timestamp));
    char display[BUFFER_SIZE + 48];
    snprintf(display, sizeof(display), "[%s] [You]: %s\r\n", timestamp, buffer);
    AppendChat(display);
    
    // Clear input field
    SetWindowText(hInputField, "");
    SetFocus(hInputField);
}

// Connect to server
BOOL ConnectToServer(const char* ip, int port) {
    // Create socket
    client_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (client_socket == INVALID_SOCKET) {
        return FALSE;
    }
    
    // Setup server address
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = inet_addr(ip);
    
    // Connect
    if (connect(client_socket, (struct sockaddr*)&server_addr, sizeof(server_addr)) == SOCKET_ERROR) {
        closesocket(client_socket);
        client_socket = INVALID_SOCKET;
        return FALSE;
    }
    
    // Set up async socket notifications
    if (WSAAsyncSelect(client_socket, hMainWnd, WM_SOCKET, FD_READ | FD_CLOSE) == SOCKET_ERROR) {
        closesocket(client_socket);
        client_socket = INVALID_SOCKET;
        return FALSE;
    }
    
    // Send username as first message
    send(client_socket, username, (int)strlen(username), 0);
    
    connected = TRUE;
    return TRUE;
}

// Disconnect from server
void Disconnect(void) {
    if (client_socket != INVALID_SOCKET) {
        // Send quit command
        send(client_socket, "/quit", 5, 0);
        closesocket(client_socket);
        client_socket = INVALID_SOCKET;
    }
    connected = FALSE;
}

// Update UI based on connection status
void UpdateConnectionStatus(BOOL isConnected) {
    connected = isConnected;
    
    // Invalidate the status label area to clear old text
    RECT rect;
    GetWindowRect(hStatusLabel, &rect);
    MapWindowPoints(HWND_DESKTOP, hMainWnd, (LPPOINT)&rect, 2);
    InvalidateRect(hMainWnd, &rect, TRUE);
    
    if (isConnected) {
        SetWindowText(hStatusLabel, "Status: Connected");
        SetWindowText(hConnectButton, "Disconnect");
        EnableWindow(hSendButton, TRUE);
        EnableWindow(hIpInput, FALSE);
        EnableWindow(hUserInput, FALSE);
        SetFocus(hInputField);
    } else {
        SetWindowText(hStatusLabel, "Status: Disconnected");
        SetWindowText(hConnectButton, "Connect");
        EnableWindow(hSendButton, FALSE);
        EnableWindow(hIpInput, TRUE);
        EnableWindow(hUserInput, TRUE);
        ClearUserList();
    }
}

// Handle socket events
void HandleSocketMessage(WPARAM wParam, LPARAM lParam) {
    if (WSAGETSELECTERROR(lParam)) {
        AppendChat("[Error]: Connection error\r\n");
        Disconnect();
        UpdateConnectionStatus(FALSE);
        return;
    }
    
    switch (WSAGETSELECTEVENT(lParam)) {
        case FD_READ: {
            char buffer[BUFFER_SIZE];
            int bytes = recv(client_socket, buffer, sizeof(buffer) - 1, 0);
            
            if (bytes > 0) {
                buffer[bytes] = '\0';
                
                // Process buffer line by line to handle mixed messages
                char* line = strtok(buffer, "\n");
                while (line != NULL) {
                    // Remove trailing \r if present
                    size_t len = strlen(line);
                    if (len > 0 && line[len-1] == '\r') {
                        line[len-1] = '\0';
                    }
                    
                    // Check if this line is a user list update
                    if (strncmp(line, USERLIST_PREFIX, strlen(USERLIST_PREFIX)) == 0) {
                        // Extract user list (after prefix)
                        char* userlist = line + strlen(USERLIST_PREFIX);
                        UpdateUserList(userlist);
                    } else if (strlen(line) > 0) {
                        // Regular message - append with newline
                        char display[BUFFER_SIZE];
                        snprintf(display, sizeof(display), "%s\r\n", line);
                        AppendChat(display);
                    }
                    
                    line = strtok(NULL, "\n");
                }
            }
            break;
        }
        
        case FD_CLOSE:
            AppendChat("[Server]: Connection closed by server\r\n");
            Disconnect();
            UpdateConnectionStatus(FALSE);
            break;
    }
}

// Get current timestamp in HH:MM format
void GetTimestamp(char* buffer, size_t size) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    snprintf(buffer, size, "%02d:%02d", st.wHour, st.wMinute);
}

// Update the user list display
void UpdateUserList(const char* userlist) {
    // Clear existing list
    SendMessage(hUserList, LB_RESETCONTENT, 0, 0);
    
    if (strlen(userlist) == 0) return;
    
    // Parse comma-separated usernames
    char listCopy[BUFFER_SIZE];
    strncpy(listCopy, userlist, sizeof(listCopy) - 1);
    listCopy[sizeof(listCopy) - 1] = '\0';
    
    char* token = strtok(listCopy, ",");
    while (token != NULL) {
        // Trim whitespace
        while (*token == ' ') token++;
        if (strlen(token) > 0) {
            SendMessage(hUserList, LB_ADDSTRING, 0, (LPARAM)token);
        }
        token = strtok(NULL, ",");
    }
}

// Clear the user list
void ClearUserList(void) {
    SendMessage(hUserList, LB_RESETCONTENT, 0, 0);
}
