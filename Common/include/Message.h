/*!*****************************************************************************
\file    Message.h
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  Defines the message protocol for all inter-process communication in the
  BitRaider2 system. Messages are JSON envelopes containing a type, timestamp,
  and payload. Functions include:

  - MessageTypeToString
      Converts a MessageType enum value to its string representation.

  - StringToMessageType
      Converts a string to the corresponding MessageType enum value.

  - Serialize
      Wraps a JSON payload with a type and timestamp into a serialized JSON
      envelope string.

  - Deserialize
      Parses a serialized JSON envelope string and returns the MessageType
      and payload.
*******************************************************************************/
#pragma once /* include guard */

#include <string> /* std::string support */
#include <utility> /* std::pair support */
#include <nlohmann/json.hpp> /* JSON library */

namespace Common { /* IPC message namespace */

// Enumerates all supported message types
enum class MessageType {
  STOCK_UPDATE, /* live stock data */
  CRYPTO_UPDATE, /* live crypto data */
  SUBSCRIBE, /* subscription request */
  SUBSCRIBE_ACK, /* subscription confirmed */
  UNSUBSCRIBE, /* unsubscribe request */
  CHAT_MESSAGE, /* user chat message */
  CHAT_BROADCAST, /* broadcast to all */
  HEARTBEAT, /* keep-alive ping */
  ERROR_MSG, /* error notification */
  DISCONNECT /* client disconnect */
};

// Converts a MessageType to its string form
std::string MessageTypeToString(MessageType type);
// Converts a string to a MessageType enum value
MessageType StringToMessageType(const std::string& str);

class Message { /* JSON message envelope */
public: /* public static interface */
  // Serializes payload and type into JSON string
  static std::string Serialize(
    const nlohmann::json& payload, MessageType type);

  // Deserializes JSON string into type and payload
  static std::pair<MessageType, nlohmann::json> Deserialize(
    const std::string& jsonString);
};

} // namespace Common
