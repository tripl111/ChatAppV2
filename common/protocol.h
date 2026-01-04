#ifndef PROTOCOL_H
#define PROTOCOL_H

// Server configuration
#define SERVER_PORT     9090
#define SERVER_IP       "127.0.0.1"

// Buffer sizes
#define BUFFER_SIZE     1024
#define USERNAME_LEN    32
#define MAX_CLIENTS     10

// Message types
#define MSG_CHAT        1
#define MSG_JOIN        2
#define MSG_LEAVE       3
#define MSG_USERLIST    4

// Message prefixes for parsing
#define USERLIST_PREFIX "!USERLIST:"

#endif // PROTOCOL_H
