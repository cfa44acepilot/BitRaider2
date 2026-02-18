/*!*****************************************************************************
\file    Message.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  Implementation of the message serialization protocol. All messages in the
  BitRaider2 system are JSON envelopes containing a type string, a
  millisecond-precision timestamp, and a payload object. Functions include:

  - MessageTypeToString
      Maps each MessageType enum value to its wire-format string
      (e.g., STOCK_UPDATE, CRYPTO_UPDATE, SUBSCRIBE, CHAT_MESSAGE).

  - StringToMessageType
      Parses a wire-format string back into a MessageType enum, throwing
      on unknown types.

  - Serialize
      Creates a JSON envelope with type, timestamp, and payload, then
      serializes to a string.

  - Deserialize
      Parses a JSON string, extracts the MessageType and payload, and
      returns them as a pair.
*******************************************************************************/
// Include the Message header for class and enum decls
#include "Message.h"
#include <chrono>       /* chrono utilities for timestamps */
#include <stdexcept>    /* std::runtime_error support */

namespace Common {      /* open Common namespace */

// Convert a MessageType enum to its wire-format string
std::string MessageTypeToString(MessageType type) {
  switch (type) {       /* branch on enum value */
    case MessageType::STOCK_UPDATE:
      return "STOCK_UPDATE"; /* stock update wire name */
    case MessageType::CRYPTO_UPDATE:
      return "CRYPTO_UPDATE"; /* crypto wire name */
    case MessageType::SUBSCRIBE:
      return "SUBSCRIBE"; /* subscribe wire name */
    case MessageType::SUBSCRIBE_ACK:
      return "SUBSCRIBE_ACK"; /* ack wire name */
    case MessageType::UNSUBSCRIBE:
      return "UNSUBSCRIBE"; /* unsubscribe wire name */
    case MessageType::CHAT_MESSAGE:
      return "CHAT_MESSAGE"; /* chat msg wire name */
    case MessageType::CHAT_BROADCAST:
      return "CHAT_BROADCAST"; /* broadcast wire name */
    case MessageType::HEARTBEAT:
      return "HEARTBEAT"; /* heartbeat wire name */
    case MessageType::ERROR_MSG:
      return "ERROR";   /* error wire name */
    case MessageType::DISCONNECT:
      return "DISCONNECT"; /* disconnect wire name */
    default:
      return "UNKNOWN"; /* fallback for bad values */
  }
}                       /* end MessageTypeToString */

// Parse a wire-format string into a MessageType enum
MessageType StringToMessageType(
    const std::string& str) {
  if (str == "STOCK_UPDATE") /* check stock update */
    return MessageType::STOCK_UPDATE;
  if (str == "CRYPTO_UPDATE") /* check crypto */
    return MessageType::CRYPTO_UPDATE;
  if (str == "SUBSCRIBE") /* check subscribe */
    return MessageType::SUBSCRIBE;
  if (str == "SUBSCRIBE_ACK") /* check ack */
    return MessageType::SUBSCRIBE_ACK;
  if (str == "UNSUBSCRIBE") /* check unsubscribe */
    return MessageType::UNSUBSCRIBE;
  if (str == "CHAT_MESSAGE") /* check chat message */
    return MessageType::CHAT_MESSAGE;
  // Check for chat broadcast wire string
  if (str == "CHAT_BROADCAST")
    return MessageType::CHAT_BROADCAST;
  if (str == "HEARTBEAT") /* check heartbeat */
    return MessageType::HEARTBEAT;
  if (str == "ERROR")   /* check error */
    return MessageType::ERROR_MSG;
  if (str == "DISCONNECT") /* check disconnect */
    return MessageType::DISCONNECT;
  // Throw on unrecognized message type string
  throw std::runtime_error(
    "Unknown message type: " + str);
}                       /* end StringToMessageType */

// Serialize a payload and type into a JSON envelope
std::string Message::Serialize(
    const nlohmann::json& payload,
    MessageType type) {
  // Get the current system time
  auto now = std::chrono::system_clock::now();
  // Cast current time to milliseconds since epoch
  auto ms = std::chrono::duration_cast<
    std::chrono::milliseconds>(
    now.time_since_epoch()).count();

  nlohmann::json envelope; /* create JSON envelope */
  // Set the type field to the wire-format string
  envelope["type"] = MessageTypeToString(type);
  envelope["timestamp"] = ms; /* set timestamp */
  envelope["payload"] = payload; /* attach payload */

  return envelope.dump(); /* serialize to string */
}                       /* end Serialize */

// Deserialize a JSON string into type and payload
std::pair<MessageType, nlohmann::json>
Message::Deserialize(
    const std::string& jsonString) {
  // Parse the raw JSON string
  auto json = nlohmann::json::parse(jsonString);

  // Extract and convert the message type field
  MessageType type = StringToMessageType(
    json["type"].get<std::string>());
  // Extract the payload object
  nlohmann::json payload = json["payload"];

  return { type, payload }; /* return the pair */
}                       /* end Deserialize */

} // namespace Common
