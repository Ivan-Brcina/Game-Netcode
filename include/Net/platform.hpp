#pragma once

//This code makes sure platform independency mainly for handling sockets
#define PLATFORM_WIN 1
#define PLATFORM_UNIX 2
#define PLATFORM_MAC 3

#if defined(_WIN32)
#define PLATFORM PLATFORM_WIN
#elif defined(__APPLE__)
#define PLATFORM PLATFORM_MAC
#else
#define PLATFORM PLATFORM_UNIX
#endif

#if(PLATFORM == PLATFORM_WIN)
	#include <winsock2.h>
	#include <ws2tcpip.h>
    using socket_t = SOCKET;
    constexpr socket_t INVALID_SOCK = INVALID_SOCKET;
    inline bool wouldBlock(int e) { return e == WSAEWOULDBLOCK;}
    inline int getLastError() { return WSAGetLastError();}
#else
	#include <netdb.h>
	#include <unistd.h>
    #include <arpa/inet.h>
    using socket_t = int;
    constexpr socket_T INVALID_SOCK = -1;
    bool wouldBlock(int e) { return e == EWOULDBLOCK;}
    int getLastError() { return errno;}
#endif