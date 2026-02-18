/*!*****************************************************************************
\file    UdpSocket.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  Implementation of the UdpSocket class. Handles UDP multicast communication
  for publishing and receiving market data datagrams. Functions include:

  - UdpSocket (constructor)
      Creates a UDP socket via Winsock2 and initializes the target address.

  - ~UdpSocket (destructor)
      Closes the socket on destruction.

  - SetMulticastTarget
      Configures the destination multicast group address, port, and TTL for
      outbound datagrams.

  - JoinMulticast
      Binds to a port, enables SO_REUSEADDR, and joins a multicast group
      via IP_ADD_MEMBERSHIP for receiving datagrams.

  - SendMessage
      Sends a string as a UDP datagram to the configured multicast target
      via sendto().

  - ReceiveMessage
      Receives a UDP datagram into a 64KB buffer via recvfrom(), returning
      the data as a string or nullopt on failure.

  - Close
      Closes the UDP socket handle.
*******************************************************************************/
// Include UdpSocket class declaration
#include "UdpSocket.h"
// Include TcpSocket for WinsockInit
#include "TcpSocket.h"
#include "Logger.h" /* Include logging utility */
#include <stdexcept> /* For std::runtime_error */

namespace Common { /* Begin Common namespace */

// Constructor: init socket to invalid, then create
UdpSocket::UdpSocket() : socket_(INVALID_SOCKET) {
  static WinsockInit wsinit; /* Init Winsock once */
  // Create a UDP datagram socket
  socket_ = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  // Check if socket creation failed
  if (socket_ == INVALID_SOCKET) {
    throw std::runtime_error( /* Throw on failure */
      "Failed to create UDP socket: "
      + std::to_string(WSAGetLastError()));
  } /* End socket error check */
  targetAddr_ = {}; /* Zero-init target address */
} /* End constructor */

UdpSocket::~UdpSocket() { /* Destructor */
  Close(); /* Release the socket handle */
} /* End destructor */

// Set outbound multicast group and port
void UdpSocket::SetMulticastTarget(
  const std::string& group, uint16_t port) {
  // Set address family to IPv4
  targetAddr_.sin_family = AF_INET;
  // Convert port to network byte order
  targetAddr_.sin_port = htons(port);
  // Parse multicast group IP string
  inet_pton(AF_INET, group.c_str(),
    &targetAddr_.sin_addr);
  hasTarget_ = true; /* Mark target as configured */

  int ttl = 1; /* Multicast TTL of 1 hop */
  // Apply TTL option to the socket
  setsockopt(socket_, IPPROTO_IP,
    IP_MULTICAST_TTL,
    reinterpret_cast<const char*>(&ttl),
    sizeof(ttl));
} /* End SetMulticastTarget */

// Join a multicast group for receiving
void UdpSocket::JoinMulticast(
  const std::string& group, uint16_t port) {
  int opt = 1; /* Enable address reuse flag */
  // Set SO_REUSEADDR on the socket
  setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR,
    reinterpret_cast<const char*>(&opt),
    sizeof(opt));

  // Initialize bind address structure
  sockaddr_in bindAddr{};
  bindAddr.sin_family = AF_INET; /* IPv4 family */
  bindAddr.sin_port = htons(port); /* Set port */
  // Bind to all local interfaces
  bindAddr.sin_addr.s_addr = INADDR_ANY;

  // Bind socket to the specified port
  if (bind(socket_,
    reinterpret_cast<sockaddr*>(&bindAddr),
    sizeof(bindAddr)) == SOCKET_ERROR) {
    throw std::runtime_error( /* Throw on failure */
      "UDP bind failed on port "
      + std::to_string(port) + ": "
      + std::to_string(WSAGetLastError()));
  } /* End bind error check */

  ip_mreq mreq{}; /* Multicast request struct */
  // Parse group address into mreq
  inet_pton(AF_INET, group.c_str(),
    &mreq.imr_multiaddr);
  // Use any local interface for multicast
  mreq.imr_interface.s_addr = INADDR_ANY;

  // Request to join the multicast group
  if (setsockopt(socket_, IPPROTO_IP,
    IP_ADD_MEMBERSHIP,
    reinterpret_cast<const char*>(&mreq),
    sizeof(mreq)) == SOCKET_ERROR) {
    throw std::runtime_error( /* Throw on failure */
      "Failed to join multicast group "
      + group + ": "
      + std::to_string(WSAGetLastError()));
  } /* End join error check */
} /* End JoinMulticast */

// Send a UDP datagram to multicast target
void UdpSocket::SendMessage(
  const std::string& message) {
  if (!hasTarget_) { /* Verify target is set */
    throw std::runtime_error( /* Throw if not */
      "No multicast target set");
  } /* End target check */
  // Transmit message via sendto
  int sent = sendto(socket_, message.data(),
    static_cast<int>(message.size()), 0,
    reinterpret_cast<const sockaddr*>(&targetAddr_),
    sizeof(targetAddr_));
  if (sent == SOCKET_ERROR) { /* Check send result */
    throw std::runtime_error( /* Throw on failure */
      "UDP send failed: "
      + std::to_string(WSAGetLastError()));
  } /* End send error check */
} /* End SendMessage */

// Receive a UDP datagram, return as string
std::optional<std::string>
UdpSocket::ReceiveMessage() {
  char buffer[65536]; /* 64KB receive buffer */
  sockaddr_in from{}; /* Sender address struct */
  int fromLen = sizeof(from); /* Address length */

  // Read datagram from socket into buffer
  int received = recvfrom(socket_, buffer,
    sizeof(buffer), 0,
    reinterpret_cast<sockaddr*>(&from),
    &fromLen);
  if (received <= 0) { /* Check for failure */
    return std::nullopt; /* Return empty on error */
  } /* End receive check */

  // Return received data as a string
  return std::string(buffer, received);
} /* End ReceiveMessage */

void UdpSocket::Close() { /* Close the UDP socket */
  // Check if socket is valid before closing
  if (socket_ != INVALID_SOCKET) {
    closesocket(socket_); /* Close Winsock handle */
    // Mark socket as invalid after close
    socket_ = INVALID_SOCKET;
  } /* End validity check */
} /* End Close */

} // namespace Common
