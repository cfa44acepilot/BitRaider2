/*!*****************************************************************************
\file    main.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: SubscriptionServer
\date    02/17/2026

\brief
  Central hub that receives market data from StockServer and CryptoServer
  via UDP multicast and forwards filtered updates to subscribed TCP clients.
  Manages per-client subscription state including feed selection and symbol
  filters. Functions include:

  - ForwardToSubscribers
      Iterates over all connected clients and sends a market data message
      to those subscribed to the matching feed type and symbol.

  - MulticastReceiveThread
      Joins the multicast group, receives UDP datagrams, deserializes them,
      and calls ForwardToSubscribers for STOCK_UPDATE and CRYPTO_UPDATE
      messages.

  - HandleClient
      Per-client thread that processes SUBSCRIBE messages, updates the
      client's feed subscriptions and symbol filters, and sends
      SUBSCRIBE_ACK confirmations.

  - main
      Loads configuration, starts the multicast receiver thread, binds the
      TCP listener, and spawns a detached thread for each accepted client.
*******************************************************************************/
// Include TCP socket wrapper
#include "TcpSocket.h"
// Include UDP socket wrapper
#include "UdpSocket.h"
// Include message serialization utilities
#include "Message.h"
// Include configuration file loader
#include "Config.h"
// Include logging macros
#include "Logger.h"
#include <thread> /* threading support */
#include <mutex> /* mutual exclusion */
#include <atomic> /* atomic operations */
#include <map> /* ordered associative container */
#include <set> /* ordered unique container */
#include <vector> /* dynamic array container */
#include <string> /* string class */
#include <algorithm> /* standard algorithms */

using namespace Common; /* import Common ns */

struct ClientSubscription { /* per-client state */
  TcpSocket* socket; /* TCP connection handle */
  std::string address; /* peer address string */
  // set of subscribed stock ticker symbols
  std::set<std::string> stockSymbols;
  // set of subscribed crypto ticker symbols
  std::set<std::string> cryptoSymbols;
  // whether client wants stock feed
  bool subscribedStocks = false;
  // whether client wants crypto feed
  bool subscribedCrypto = false;
};

// global map of client ID to subscription state
static std::map<int, ClientSubscription> g_clients;
// mutex guarding g_clients map
static std::mutex g_clientsMutex;
// flag to signal server shutdown
static std::atomic<bool> g_running{ true };
// counter for assigning unique client IDs
static std::atomic<int> g_nextClientId{ 1 };

// send market data to all matching subscribers
void ForwardToSubscribers(
  MessageType type, /* message category */
  const nlohmann::json& payload, /* JSON body */
  const std::string& rawMsg) { /* raw wire msg */
  // extract symbol from the payload
  std::string symbol = payload.value("symbol", "");

  // lock client map for safe iteration
  std::lock_guard<std::mutex> lock(g_clientsMutex);
  for (auto& [id, client] : g_clients) { /* each */
    bool shouldSend = false; /* send flag */

    // check if client subscribes to stock feed
    if (type == MessageType::STOCK_UPDATE
      && client.subscribedStocks) {
      // send if no filter or symbol matches
      if (client.stockSymbols.empty()
        || client.stockSymbols.count(symbol)) {
        shouldSend = true; /* mark for send */
      }
    // check if client subscribes to crypto feed
    } else if (type == MessageType::CRYPTO_UPDATE
      && client.subscribedCrypto) {
      // send if no filter or symbol matches
      if (client.cryptoSymbols.empty()
        || client.cryptoSymbols.count(symbol)) {
        shouldSend = true; /* mark for send */
      }
    }

    if (shouldSend) { /* forward if matched */
      try { /* attempt send */
        // send raw message to the client socket
        client.socket->SendMessage(rawMsg);
      } catch (const std::exception& e) {
        LOG_ERROR("Failed to forward to client "
          + std::to_string(id) + ": " + e.what());
      }
    }
  }
}

// thread entry: receive multicast UDP datagrams
void MulticastReceiveThread(
  const std::string& group, /* multicast IP */
  uint16_t port) { /* multicast port */
  try { /* outer error boundary */
    UdpSocket udp; /* create UDP socket */
    // join the multicast group on given port
    udp.JoinMulticast(group, port);

    LOG_INFO("Listening for multicast data on "
      + group + ":" + std::to_string(port));

    while (g_running) { /* main receive loop */
      // block until a datagram arrives
      auto msg = udp.ReceiveMessage();
      if (!msg.has_value()) continue; /* skip empty */

      try { /* parse received datagram */
        // deserialize into type and JSON payload
        auto [type, payload] =
          Message::Deserialize(msg.value());

        // only forward stock or crypto updates
        if (type == MessageType::STOCK_UPDATE
          || type == MessageType::CRYPTO_UPDATE) {
          // dispatch to subscribed clients
          ForwardToSubscribers(
            type, payload, msg.value());
        }
      } catch (const std::exception& e) {
        LOG_ERROR(
          "Failed to parse multicast message: "
          + std::string(e.what()));
      }
    }
  } catch (const std::exception& e) {
    LOG_ERROR("Multicast receive thread fatal: "
      + std::string(e.what()));
  }
}

// per-client thread: handle subscribe messages
void HandleClient(TcpSocket* sock,
  std::string address) { /* peer addr */
  LOG_INFO("Client connected: " + address);

  int clientId = -1; /* unassigned initially */

  while (g_running) { /* client message loop */
    try { /* catch client errors */
      // wait for the next message from client
      auto msg = sock->ReceiveMessage();
      if (!msg.has_value()) { /* connection lost */
        LOG_INFO("Client disconnected: " + address);
        break; /* exit loop on disconnect */
      }

      // deserialize the incoming message
      auto [type, payload] = Message::Deserialize(
        msg.value());

      // handle subscription request
      if (type == MessageType::SUBSCRIBE) {
        if (clientId == -1) { /* first subscribe */
          // assign a unique client ID
          clientId = g_nextClientId++;
        }

        // build new subscription state
        ClientSubscription sub;
        sub.socket = sock; /* store socket ptr */
        sub.address = address; /* store address */

        // parse requested feed types
        if (payload.contains("feeds")) {
          // iterate over each feed entry
          for (const auto& feed :
            payload["feeds"]) {
            // extract feed name as string
            std::string f =
              feed.get<std::string>();
            // enable stock feed subscription
            if (f == "stocks")
              sub.subscribedStocks = true;
            // enable crypto feed subscription
            else if (f == "crypto")
              sub.subscribedCrypto = true;
          }
        }

        // parse optional symbol filters
        if (payload.contains("filters")) {
          // get filters object reference
          const auto& filters = payload["filters"];
          // check for stock symbol filter list
          if (filters.contains("stocks")
            && filters["stocks"]
              .contains("symbols")) {
            // add each stock symbol to filter set
            for (const auto& s :
              filters["stocks"]["symbols"]) {
              sub.stockSymbols.insert(
                s.get<std::string>());
            }
          }
          // check for crypto symbol filter list
          if (filters.contains("crypto")
            && filters["crypto"]
              .contains("symbols")) {
            // add each crypto symbol to filter set
            for (const auto& s :
              filters["crypto"]["symbols"]) {
              sub.cryptoSymbols.insert(
                s.get<std::string>());
            }
          }
        }

        { /* scoped lock block */
          // lock and update the client map
          std::lock_guard<std::mutex> lock(
            g_clientsMutex);
          // store subscription by client ID
          g_clients[clientId] = std::move(sub);
        }

        LOG_INFO("Client "
          + std::to_string(clientId)
          + " subscribed from " + address);

        // build acknowledgment payload
        nlohmann::json ackPayload;
        // set client ID in ack
        ackPayload["clientId"] = clientId;
        // set status in ack
        ackPayload["status"] = "ok";
        // serialize the ack message
        std::string ack = Message::Serialize(
          ackPayload, MessageType::SUBSCRIBE_ACK);
        try { /* attempt to send ack */
          // send ack back to client
          sock->SendMessage(ack);
        } catch (...) {} /* ignore send failure */
      }
    } catch (const std::exception& e) {
      LOG_ERROR("Error from " + address + ": "
        + e.what());
      break; /* exit on unrecoverable error */
    }
  }

  if (clientId >= 0) { /* was registered */
    // lock and remove client from map
    std::lock_guard<std::mutex> lock(g_clientsMutex);
    g_clients.erase(clientId); /* remove entry */
    LOG_INFO("Client " + std::to_string(clientId)
      + " removed");
  }

  delete sock; /* free heap-allocated socket */
}

int main() {
  try {
    LOG_INFO("SubscriptionServer starting...");

    Config config = Config::LoadFromFile("config.json");
    const auto& json = config.GetJson();

    uint16_t tcpPort = json["port"].get<uint16_t>();

    const auto& mc = json["multicast"];
    std::string mcGroup = mc["group"].get<std::string>();
    uint16_t mcPort = mc["port"].get<uint16_t>();

    // Start multicast receiver thread for
    // Stock/Crypto data
    std::thread mcThread(
      MulticastReceiveThread, mcGroup, mcPort);
    mcThread.detach();

    // TCP listener for client subscriptions
    TcpSocket server;
    server.Bind("0.0.0.0", tcpPort);
    server.Listen();

    LOG_INFO("SubscriptionServer TCP on port "
      + std::to_string(tcpPort)
      + ", multicast on " + mcGroup + ":"
      + std::to_string(mcPort));

    while (g_running) {
      try {
        TcpSocket clientSock = server.Accept();
        std::string addr =
          clientSock.GetPeerAddress();

        auto* sock =
          new TcpSocket(std::move(clientSock));
        std::thread(HandleClient, sock, addr)
          .detach();
      } catch (const std::exception& e) {
        if (g_running) {
          LOG_ERROR("Accept error: "
            + std::string(e.what()));
        }
      }
    }
  } catch (const std::exception& e) {
    LOG_ERROR("SubscriptionServer fatal: "
      + std::string(e.what()));
    return 1;
  }

  return 0;
}
