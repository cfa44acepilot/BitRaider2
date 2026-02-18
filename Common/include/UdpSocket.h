/*!*****************************************************************************
\file    UdpSocket.h
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  RAII wrapper around Winsock2 UDP sockets with multicast support. Used by
  data servers to publish market data and by the SubscriptionServer to
  receive multicast datagrams. Functions include:

  - SetMulticastTarget
      Configures the socket to send datagrams to a multicast group and port.

  - JoinMulticast
      Binds the socket and joins a multicast group to receive datagrams.

  - SendMessage
      Sends a string as a UDP datagram to the configured multicast target.

  - ReceiveMessage
      Receives a UDP datagram, returning nullopt on failure.

  - Close
      Closes the UDP socket.
*******************************************************************************/
#pragma once /* include guard */

#ifndef WIN32_LEAN_AND_MEAN /* check lean macro */
#define WIN32_LEAN_AND_MEAN /* reduce windows headers */
#endif /* end lean check */

#include <winsock2.h> /* Winsock2 API */
#include <ws2tcpip.h> /* TCP/IP extensions */
#include <string> /* std::string */
#include <optional> /* std::optional */

// link against Winsock2 library
#pragma comment(lib, "Ws2_32.lib")

namespace Common { /* Common namespace */

class UdpSocket { /* UDP socket wrapper */
public: /* public interface */
  UdpSocket(); /* default constructor */
  ~UdpSocket(); /* destructor */

  // deleted copy constructor
  UdpSocket(const UdpSocket&) = delete;
  // deleted copy assignment
  UdpSocket& operator=(const UdpSocket&) = delete;

  // Sender: configure multicast destination
  void SetMulticastTarget(
    const std::string& group, uint16_t port);

  // Receiver: bind and join multicast group
  void JoinMulticast(
    const std::string& group, uint16_t port);

  // send a UDP datagram
  void SendMessage(const std::string& message);
  // receive a UDP datagram
  std::optional<std::string> ReceiveMessage();

  void Close(); /* close the socket */

private: /* private members */
  SOCKET socket_; /* raw Winsock handle */
  sockaddr_in targetAddr_; /* multicast target */
  bool hasTarget_ = false; /* target configured */
}; /* end UdpSocket */

} // namespace Common
