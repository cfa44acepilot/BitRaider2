/*!*****************************************************************************
\file    TcpSocket.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  Implementation of the TcpSocket and WinsockInit classes. Provides reliable
  TCP communication with 4-byte length-prefixed message framing for the
  BitRaider2 system. Functions include:

  - WinsockInit (constructor/destructor)
      Reference-counted Winsock2 initialization and cleanup via WSAStartup
      and WSACleanup.

  - TcpSocket (constructors/destructor/move)
      RAII socket lifecycle management with move semantics.

  - Bind
      Binds to a local address and port with SO_REUSEADDR enabled.

  - Listen
      Places the socket in listening mode with a configurable backlog.

  - Accept
      Accepts an incoming TCP connection and returns a new TcpSocket.

  - Connect
      Resolves a hostname via getaddrinfo and connects to the remote host.

  - SendMessage
      Sends a 4-byte network-order length prefix followed by the message
      payload.

  - ReceiveMessage
      Reads the 4-byte length prefix, then reads the full payload, returning
      nullopt on disconnection.

  - Close
      Performs a graceful shutdown (SD_BOTH) and closes the socket.

  - IsValid
      Checks if the socket handle is not INVALID_SOCKET.

  - GetHandle
      Returns the raw SOCKET handle.

  - GetPeerAddress
      Retrieves the remote peer's IP and port as a formatted string.

  - SendAll
      Loops send() until all bytes are transmitted.

  - RecvAll
      Loops recv() until all requested bytes are received or the connection
      drops.
*******************************************************************************/
// Include TcpSocket class declaration
#include "TcpSocket.h"
#include "Logger.h" /* Include logging utility */
#include <stdexcept> /* For std::runtime_error */
#include <cstring> /* For C string functions */

namespace Common { /* Begin Common namespace */

// Initialize static reference count to zero
int WinsockInit::refCount_ = 0;

WinsockInit::WinsockInit() { /* Constructor */
  if (refCount_ == 0) { /* First instance */
    WSADATA wsaData; /* Winsock data struct */
    // Call WSAStartup requesting version 2.2
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) { /* Startup failed */
      throw std::runtime_error(
        "WSAStartup failed: " + std::to_string(result));
    }
  }
  ++refCount_; /* Track active instances */
}

WinsockInit::~WinsockInit() { /* Destructor */
  --refCount_; /* Decrement reference count */
  if (refCount_ == 0) { /* Last instance */
    WSACleanup(); /* Release Winsock resources */
  }
}

// Default constructor creates a TCP socket
TcpSocket::TcpSocket() : socket_(INVALID_SOCKET) {
  // Create a new TCP stream socket
  socket_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (socket_ == INVALID_SOCKET) { /* Creation failed */
    throw std::runtime_error(
      "Failed to create socket: "
      + std::to_string(WSAGetLastError()));
  }
}

// Construct from existing SOCKET handle
TcpSocket::TcpSocket(SOCKET sock) : socket_(sock) {}

TcpSocket::~TcpSocket() { /* Destructor */
  Close(); /* Release the socket */
}

// Move constructor transfers socket ownership
TcpSocket::TcpSocket(TcpSocket&& other) noexcept
  : socket_(other.socket_) {
  // Invalidate the source socket
  other.socket_ = INVALID_SOCKET;
}

// Move assignment operator
TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept {
  if (this != &other) { /* Guard self-assignment */
    Close(); /* Close current socket */
    socket_ = other.socket_; /* Take ownership */
    // Invalidate the source socket
    other.socket_ = INVALID_SOCKET;
  }
  return *this; /* Return self reference */
}

// Bind socket to address and port
void TcpSocket::Bind(
  const std::string& address, uint16_t port) {
  sockaddr_in addr{}; /* Socket address struct */
  addr.sin_family = AF_INET; /* Use IPv4 */
  addr.sin_port = htons(port); /* Network byte order */

  // Check for wildcard address binding
  if (address.empty() || address == "0.0.0.0") {
    addr.sin_addr.s_addr = INADDR_ANY; /* Bind all */
  } else {
    // Convert text IP to binary form
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);
  }

  int opt = 1; /* Enable option value */
  // Allow address reuse to avoid bind errors
  setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR,
    reinterpret_cast<const char*>(&opt), sizeof(opt));

  // Bind the socket to the specified address
  if (bind(socket_, reinterpret_cast<sockaddr*>(&addr),
    sizeof(addr)) == SOCKET_ERROR) {
    throw std::runtime_error(
      "Bind failed on port " + std::to_string(port)
      + ": " + std::to_string(WSAGetLastError()));
  }
}

// Start listening for incoming connections
void TcpSocket::Listen(int backlog) {
  // Place socket in listening state
  if (listen(socket_, backlog) == SOCKET_ERROR) {
    throw std::runtime_error(
      "Listen failed: "
      + std::to_string(WSAGetLastError()));
  }
}

// Accept an incoming connection
TcpSocket TcpSocket::Accept() {
  sockaddr_in clientAddr{}; /* Client address info */
  int addrLen = sizeof(clientAddr); /* Address length */
  // Accept next pending connection
  SOCKET clientSock = accept(socket_,
    reinterpret_cast<sockaddr*>(&clientAddr), &addrLen);
  if (clientSock == INVALID_SOCKET) { /* Accept failed */
    throw std::runtime_error(
      "Accept failed: "
      + std::to_string(WSAGetLastError()));
  }
  return TcpSocket(clientSock); /* Wrap in TcpSocket */
}

// Connect to a remote host and port
void TcpSocket::Connect(
  const std::string& host, uint16_t port) {
  sockaddr_in addr{}; /* Remote address struct */
  addr.sin_family = AF_INET; /* Use IPv4 */
  addr.sin_port = htons(port); /* Network byte order */

  // Set up hints for address resolution
  addrinfo hints{}, *result = nullptr;
  hints.ai_family = AF_INET; /* IPv4 only */
  hints.ai_socktype = SOCK_STREAM; /* TCP stream */

  // Resolve hostname to addresses
  int ret = getaddrinfo(
    host.c_str(), std::to_string(port).c_str(),
    &hints, &result);
  if (ret != 0) { /* Resolution failed */
    throw std::runtime_error(
      "getaddrinfo failed for " + host + ":"
      + std::to_string(port));
  }

  bool connected = false; /* Connection status flag */
  // Iterate through resolved addresses
  for (auto* ptr = result; ptr != nullptr;
    ptr = ptr->ai_next) {
    // Attempt to connect to this address
    if (connect(socket_, ptr->ai_addr,
      static_cast<int>(ptr->ai_addrlen))
      != SOCKET_ERROR) {
      connected = true; /* Connection succeeded */
      break; /* Stop trying addresses */
    }
  }
  freeaddrinfo(result); /* Free resolved addresses */

  if (!connected) { /* All attempts failed */
    throw std::runtime_error(
      "Connect failed to " + host + ":"
      + std::to_string(port) + " error: "
      + std::to_string(WSAGetLastError()));
  }
}

// Send a length-prefixed message
void TcpSocket::SendMessage(const std::string& message) {
  // Convert message length to network byte order
  uint32_t len = htonl(
    static_cast<uint32_t>(message.size()));
  // Send the 4-byte length prefix
  SendAll(reinterpret_cast<const char*>(&len), 4);
  // Send the message payload
  SendAll(message.data(),
    static_cast<int>(message.size()));
}

// Receive a length-prefixed message
std::optional<std::string> TcpSocket::ReceiveMessage() {
  uint32_t netLen = 0; /* Length prefix buffer */
  // Read the 4-byte length prefix
  if (!RecvAll(
    reinterpret_cast<char*>(&netLen), 4)) {
    return std::nullopt; /* Disconnected */
  }

  // Convert from network to host byte order
  uint32_t msgLen = ntohl(netLen);
  // Validate message length bounds
  if (msgLen == 0 || msgLen > 10 * 1024 * 1024) {
    return std::nullopt; /* Invalid length */
  }

  // Allocate buffer for the message body
  std::string buffer(msgLen, '\0');
  // Read the full message payload
  if (!RecvAll(buffer.data(),
    static_cast<int>(msgLen))) {
    return std::nullopt; /* Recv failed */
  }

  return buffer; /* Return received message */
}

void TcpSocket::Close() { /* Close the socket */
  // Check if socket is currently open
  if (socket_ != INVALID_SOCKET) {
    shutdown(socket_, SD_BOTH); /* Stop send/recv */
    closesocket(socket_); /* Release handle */
    // Mark socket as invalid
    socket_ = INVALID_SOCKET;
  }
}

// Check if socket handle is valid
bool TcpSocket::IsValid() const {
  // Compare against invalid sentinel value
  return socket_ != INVALID_SOCKET;
}

// Return the raw SOCKET handle
SOCKET TcpSocket::GetHandle() const {
  return socket_; /* Raw handle accessor */
}

// Get remote peer IP and port as string
std::string TcpSocket::GetPeerAddress() const {
  sockaddr_in addr{}; /* Peer address struct */
  int addrLen = sizeof(addr); /* Address length */
  // Query the connected peer address
  if (getpeername(socket_,
    reinterpret_cast<sockaddr*>(&addr),
    &addrLen) == SOCKET_ERROR) {
    return "unknown"; /* Lookup failed */
  }
  char ip[INET_ADDRSTRLEN]; /* IP string buffer */
  // Convert binary IP to text form
  inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip));
  // Format as "ip:port" string
  return std::string(ip) + ":"
    + std::to_string(ntohs(addr.sin_port));
}

// Send all bytes, looping until complete
void TcpSocket::SendAll(const char* data, int len) {
  int totalSent = 0; /* Bytes sent so far */
  while (totalSent < len) { /* Loop until done */
    // Send remaining bytes
    int sent = send(socket_, data + totalSent,
      len - totalSent, 0);
    if (sent == SOCKET_ERROR) { /* Send failed */
      throw std::runtime_error(
        "Send failed: "
        + std::to_string(WSAGetLastError()));
    }
    totalSent += sent; /* Advance offset */
  }
}

// Receive all bytes, looping until complete
bool TcpSocket::RecvAll(char* buffer, int len) {
  int totalRecv = 0; /* Bytes received so far */
  while (totalRecv < len) { /* Loop until done */
    // Receive remaining bytes
    int received = recv(socket_, buffer + totalRecv,
      len - totalRecv, 0);
    if (received <= 0) { /* Disconnected or error */
      return false; /* Signal failure */
    }
    totalRecv += received; /* Advance offset */
  }
  return true; /* All bytes received */
}

} // namespace Common
