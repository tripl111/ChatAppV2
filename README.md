# Chat Application

A TCP-based chat application written in C for Windows, featuring a console-based server and Win32 GUI client.

## Features

- **Multi-client support**: Server handles up to 10 simultaneous connections
- **Win32 GUI client**: Graphical interface with chat display, input field, and send button
- **Username support**: Each client chooses a username on connection
- **Join/Leave notifications**: All users are notified when someone joins or leaves
- **Real-time messaging**: Messages are broadcast to all connected clients instantly

## Project Structure

```
ChatApp2/
├── common/
│   └── protocol.h      # Shared constants (port, buffer sizes)
├── server/
│   └── server.c        # Console-based multi-threaded server
├── client/
│   └── client.c        # Win32 GUI client application
├── bin/                # Compiled executables (after build)
├── build.bat           # Build script for Visual Studio
└── README.md
```

## Building

### Prerequisites
- Visual Studio (with C/C++ workload installed)
- Windows SDK

### Build Steps

1. Open **Developer Command Prompt for Visual Studio** or **Developer PowerShell**
2. Navigate to the project directory:
   ```
   cd C:\Users\sridi\Desktop\ChatApp2
   ```
3. Run the build script:
   ```
   build.bat
   ```

This will create:
- `bin\ChatServer.exe` - The server application
- `bin\ChatClient.exe` - The client application

## Running

### Start the Server
```
bin\ChatServer.exe
```
The server will start listening on port 8080.

### Start Client(s)
```
bin\ChatClient.exe
```
Or double-click `ChatClient.exe` in Windows Explorer.

1. Enter the server IP (default: 127.0.0.1 for localhost)
2. Enter your username
3. Click **Connect**
4. Start chatting!

You can run multiple client instances to test multi-user chat.

## Configuration

Edit `common/protocol.h` to change:
- `SERVER_PORT` - Default port (8080)
- `SERVER_IP` - Default server IP for client
- `MAX_CLIENTS` - Maximum simultaneous connections (10)
- `BUFFER_SIZE` - Message buffer size (1024 bytes)

## Commands

- Type a message and press Enter or click Send to broadcast
- `/quit` - Disconnect from server (also happens when closing the window)

## Technical Details

- **Protocol**: TCP/IP using Winsock2
- **Threading**: Server spawns one thread per client using Windows threads
- **Synchronization**: CRITICAL_SECTION protects shared client list
- **GUI Integration**: Uses WSAAsyncSelect for non-blocking socket events in Win32 message loop
