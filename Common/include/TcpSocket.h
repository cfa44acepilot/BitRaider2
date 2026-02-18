/*!*****************************************************************************
\file    TcpSocket.h
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  RAII wrapper around Winsock2 TCP sockets with length-prefixed message
  framing. Supports both server (bind/listen/accept) and client (connect)
  usage patterns. Includes automatic Winsock initialization via reference
  counting. Functions include:

  - Bind
      Binds the socket to a local address and port.

  - Listen
      Puts the socket into listening mode for incoming connections.

  - Accept
      Accepts an incoming connection and returns a new TcpSocket.

  - Connect
      Connects the socket to a remote host and port.

  - SendMessage
      Sends a string message with a 4-byte network-order length prefix.

  - ReceiveMessage
      Receives a length-prefixed message, returning nullopt on disconnect.

  - Close
      Gracefully shuts down and closes the socket.

  - IsValid
      Returns whether the socket handle is valid.

  - GetHandle
      Returns the underlying SOCKET handle.

  - GetPeerAddress
      Returns the remote peer's IP:port as a string.
*******************************************************************************/
#pragma once /* include guard */

#ifndef WIN32_LEAN_AND_MEAN /* check lean flag */
#define WIN32_LEAN_AND_MEAN /* reduce win headers */
#endif /* end lean check */

#include <winsock2.h> /* Winsock2 API */
#include <ws2tcpip.h> /* TCP/IP helpers */
#include <string> /* std::string */
#include <optional> /* std::optional */

// link against the Winsock2 library
#pragma comment(lib, "Ws2_32.lib")

namespace Common { /* project namespace */

class WinsockInit { /* Winsock RAII manager */
public: /* public interface */
  WinsockInit(); /* constructor */
  ~WinsockInit(); /* destructor */
  // disable copy construction
  WinsockInit(const WinsockInit&) = delete;
  // disable copy assignment
  WinsockInit& operator=(const WinsockInit&) = delete;
private: /* private members */
  static int refCount_; /* init ref count */
}; /* end WinsockInit */

class TcpSocket { /* TCP socket wrapper */
public: /* public interface */
  TcpSocket(); /* default constructor */
  explicit TcpSocket(SOCKET sock); /* wrap handle */
  ~TcpSocket(); /* destructor */

  // disable copy construction
  TcpSocket(const TcpSocket&) = delete;
  // disable copy assignment
  TcpSocket& operator=(const TcpSocket&) = delete;

  // move constructor
  TcpSocket(TcpSocket&& other) noexcept;
  // move assignment operator
  TcpSocket& operator=(TcpSocket&& other) noexcept;

  // bind socket to address and port
  void Bind(const std::string& address, uint16_t port);
  // listen for connections
  void Listen(int backlog = SOMAXCONN);
  TcpSocket Accept(); /* accept connection */
  // connect to remote host and port
  void Connect(const std::string& host, uint16_t port);

  // send a length-prefixed message
  void SendMessage(const std::string& message);
  // receive a length-prefixed message
  std::optional<std::string> ReceiveMessage();

  void Close(); /* close the socket */
  bool IsValid() const; /* check validity */
  SOCKET GetHandle() const; /* get raw handle */
  // return peer address as string
  std::string GetPeerAddress() const;

private: /* private members */
  SOCKET socket_; /* underlying handle */
  WinsockInit winsockInit_; /* Winsock lifetime */

  // send all bytes in buffer
  void SendAll(const char* data, int len);
  // receive exactly len bytes
  bool RecvAll(char* buffer, int len);
}; /* end TcpSocket */

} // namespace Common
