/*!*****************************************************************************
\file    main.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: ChatServer
\date    02/17/2026

\brief
  TCP chat server that routes messages between connected clients. Listens on
  a configurable port and broadcasts incoming chat messages to all other
  connected clients. Functions include:

  - BroadcastMessage
      Sends a serialized message to all connected clients except the sender.

  - HandleClient
      Per-client thread that receives CHAT_MESSAGE messages and broadcasts
      them as CHAT_BROADCAST to all other connected clients.

  - main
      Loads configuration, binds the TCP listener, and spawns a detached
      thread for each accepted client connection.
*******************************************************************************/
// Include TCP socket wrapper
#include "TcpSocket.h"
// Include message serialization
#include "Message.h"
// Include configuration file loader
#include "Config.h"
// Include logging utilities
#include "Logger.h"
#include <vector> /* dynamic array container */
#include <thread> /* threading support */
#include <mutex> /* mutual exclusion */
#include <atomic> /* atomic operations */
#include <algorithm> /* std::remove */

using namespace Common; /* expose Common namespace */

struct ConnectedClient { /* client connection data */
  TcpSocket socket; /* client TCP socket */
  std::string address; /* client IP address */
}; /* end ConnectedClient */

// global list of connected clients
static std::vector<ConnectedClient*> g_clients;
// mutex guarding g_clients access
static std::mutex g_clientsMutex;
// server running flag
static std::atomic<bool> g_running{ true };

// send message to all clients except sender
void BroadcastMessage(
  const std::string& msg, /* serialized message */
  ConnectedClient* sender) { /* originating client */
  // lock client list for thread safety
  std::lock_guard<std::mutex> lock(g_clientsMutex);
  for (auto* client : g_clients) { /* iterate clients */
    if (client == sender) continue; /* skip sender */
    try { /* attempt to send */
      // forward message to this client
      client->socket.SendMessage(msg);
    } catch (const std::exception& e) { /* send failed */
      LOG_ERROR("Failed to send to "
        + client->address + ": " + e.what());
    } /* end catch */
  } /* end for */
} /* end BroadcastMessage */

// per-client handler thread function
void HandleClient(ConnectedClient* client) {
  LOG_INFO("Chat client connected: "
    + client->address);

  while (g_running) { /* main receive loop */
    try { /* attempt to receive */
      // wait for next message from client
      auto msg = client->socket.ReceiveMessage();
      if (!msg.has_value()) { /* connection closed */
        LOG_INFO("Chat client disconnected: "
          + client->address);
        break; /* exit receive loop */
      }

      // deserialize into type and payload
      auto [type, payload] = Message::Deserialize(
        msg.value());

      // check if message is a chat message
      if (type == MessageType::CHAT_MESSAGE) {
        LOG_DEBUG("Chat from "
          + payload.value("from", "unknown") + ": "
          + payload.value("message", ""));

        // re-serialize as broadcast type
        std::string broadcast = Message::Serialize(
          payload, MessageType::CHAT_BROADCAST);
        // send to all other clients
        BroadcastMessage(broadcast, client);
      } /* end if CHAT_MESSAGE */
    } catch (const std::exception& e) { /* error */
      LOG_ERROR("Error handling client "
        + client->address + ": " + e.what());
      break; /* exit on error */
    } /* end catch */
  } /* end while */

  { /* scoped lock block */
    // lock before modifying client list
    std::lock_guard<std::mutex> lock(g_clientsMutex);
    // erase-remove this client from list
    g_clients.erase(
      std::remove(g_clients.begin(),
        g_clients.end(), client),
      g_clients.end());
  } /* end scoped lock */

  // log client removal
  LOG_INFO("Client removed: " + client->address);
  delete client; /* free client memory */
} /* end HandleClient */

int main() { /* program entry point */
  try { /* top-level exception guard */
    // log server startup
    LOG_INFO("ChatServer starting...");

    // load server configuration from file
    Config config =
      Config::LoadFromFile("config.json");
    // access the parsed JSON object
    const auto& json = config.GetJson();
    // read port number from config
    uint16_t port =
      json["port"].get<uint16_t>();

    TcpSocket server; /* create server socket */
    // bind to all interfaces on configured port
    server.Bind("0.0.0.0", port);
    server.Listen(); /* start listening */

    LOG_INFO("ChatServer listening on port "
      + std::to_string(port));

    while (g_running) { /* accept loop */
      try { /* guard each accept */
        // accept incoming connection
        TcpSocket clientSock = server.Accept();
        // allocate new client record
        auto* client = new ConnectedClient();
        // store peer address string
        client->address =
          clientSock.GetPeerAddress();
        // transfer socket ownership
        client->socket = std::move(clientSock);

        { /* scoped lock for push_back */
          // lock client list
          std::lock_guard<std::mutex> lock(
            g_clientsMutex);
          // add client to global list
          g_clients.push_back(client);
        } /* end scoped lock */

        // spawn detached handler thread
        std::thread(HandleClient,
          client).detach();
      } catch (const std::exception& e) { /* err */
        if (g_running) { /* only log if running */
          LOG_ERROR("Accept error: "
            + std::string(e.what()));
        } /* end if running */
      } /* end catch */
    } /* end while accept loop */
  } catch (const std::exception& e) { /* fatal */
    LOG_ERROR("ChatServer fatal: "
      + std::string(e.what()));
    return 1; /* exit with error code */
  } /* end catch */

  return 0; /* exit success */
} /* end main */
