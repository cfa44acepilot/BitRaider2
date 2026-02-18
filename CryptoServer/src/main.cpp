/*!*****************************************************************************
\file    main.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: CryptoServer
\date    02/17/2026

\brief
  UDP multicast publisher for mock cryptocurrency market data. Loads crypto
  symbols from a text file (with fallback to config defaults), appends
  "-USD" to each ticker, generates randomized price data, and publishes
  CRYPTO_UPDATE messages via multicast every 30 seconds. Functions include:

  - GenerateBasePrice
      Generates a deterministic base price for a symbol using a hash
      function, producing values between $0.10 and $50,000.

  - LoadSymbols
      Reads crypto ticker symbols from a text file. Falls back to the
      defaultSymbols array in config.json if the file is missing or empty.
      Appends "-USD" suffix to each symbol.

  - GenerateMockCryptoData
      Generates a randomized JSON payload for a crypto symbol including
      price, change, change percent, 24h volume, 24h high, and 24h low.

  - StreamData
      Main publishing loop that iterates over all crypto symbols, generates
      mock data, serializes as CRYPTO_UPDATE messages, and sends via UDP
      multicast every 30 seconds.

  - main
      Loads configuration and symbol file, then starts the streaming loop.
*******************************************************************************/
// Include UDP socket wrapper
#include "UdpSocket.h"
// Include message serialization
#include "Message.h"
// Include configuration loader
#include "Config.h"
#include "Logger.h" /* Include logging macros */
#include <thread> /* Include thread support */
#include <atomic> /* Include atomic types */
#include <random> /* Include random number gen */
#include <chrono> /* Include time utilities */
#include <vector> /* Include vector container */
#include <string> /* Include string type */
// Include hash function support
#include <functional>

using namespace Common; /* Import Common namespace */

// Global flag to control server run state
static std::atomic<bool> g_running{ true };

struct CryptoData { /* Holds crypto symbol data */
  std::string symbol; /* Ticker symbol string */
  double basePrice; /* Base price for symbol */
}; /* End of CryptoData struct */

// Global list of crypto entries
static std::vector<CryptoData> g_cryptos;

// Compute a base price from symbol hash
static double GenerateBasePrice(
  const std::string& symbol) {
  // Hash the symbol to get a seed value
  size_t h = std::hash<std::string>{}(symbol);
  // Map hash to a price in range
  return 0.10 + (h % 500000) / 10.0;
} /* End GenerateBasePrice */

// Load symbols from file or config defaults
static void LoadSymbols(const std::string& path,
  const nlohmann::json& config) {
  // Read symbol lines from file
  auto symbols = Config::LoadLines(path);
  if (symbols.empty()) { /* Fallback needed */
    LOG_WARNING(
      "No symbols loaded from file, "
      "using config defaults");
    // Check for default symbols in config
    if (config.contains("defaultSymbols")) {
      for (const auto& s :
        config["defaultSymbols"])
        // Append each default symbol
        symbols.push_back(s.get<std::string>());
    } /* End defaultSymbols check */
  } /* End empty check */
  for (const auto& sym : symbols) {
    // Append USD trading pair suffix
    std::string ticker = sym + "-USD";
    // Store symbol with its base price
    g_cryptos.push_back(
      {ticker, GenerateBasePrice(ticker)});
  } /* End symbol loop */
  LOG_INFO("Loaded "
    + std::to_string(g_cryptos.size())
    + " crypto symbols");
} /* End LoadSymbols */

// Generate randomized mock crypto payload
nlohmann::json GenerateMockCryptoData(
  const CryptoData& crypto,
  std::mt19937& rng) {
  // 3% price fluctuation range
  double range = crypto.basePrice * 0.03;
  // Distribution for price change
  std::uniform_real_distribution<double>
    changeDist(-range, range);
  // Distribution for 24h volume
  std::uniform_real_distribution<double>
    volumeDist(1000000000.0, 50000000000.0);
  // Distribution for bid-ask spread
  std::uniform_real_distribution<double>
    spreadDist(0.001, 0.02);

  // Sample a random price change
  double change = changeDist(rng);
  // Compute current price
  double price = crypto.basePrice + change;
  // Compute percent change
  double changePercent =
    (change / crypto.basePrice) * 100.0;
  // Sample a random spread pct
  double spreadPct = spreadDist(rng);

  nlohmann::json payload; /* JSON result obj */
  // Set the ticker symbol
  payload["symbol"] = crypto.symbol;
  // Set rounded price
  payload["price"] =
    std::round(price * 100) / 100;
  // Set rounded change amount
  payload["change"] =
    std::round(change * 100) / 100;
  // Set rounded change percent
  payload["changePercent"] =
    std::round(changePercent * 100) / 100;
  // Set 24-hour trading volume
  payload["volume24h"] =
    static_cast<int64_t>(volumeDist(rng));
  // Set 24-hour high price
  payload["high24h"] =
    std::round(
      price * (1.0 + spreadPct) * 100) / 100;
  // Set 24-hour low price
  payload["low24h"] =
    std::round(
      price * (1.0 - spreadPct) * 100) / 100;

  return payload; /* Return JSON payload */
} /* End GenerateMockCryptoData */

// Publish crypto updates via multicast
void StreamData(
  const std::string& group, uint16_t port) {
  // Seed RNG with current time
  std::mt19937 rng(
    static_cast<unsigned>(
      std::chrono::steady_clock::now()
        .time_since_epoch().count()));

  UdpSocket sock; /* Create UDP socket */
  // Configure multicast destination
  sock.SetMulticastTarget(group, port);

  LOG_INFO("Publishing CRYPTO_UPDATE via multicast "
    + group + ":" + std::to_string(port));

  while (g_running) { /* Main publish loop */
    try { /* Guard against send errors */
      // Iterate over all crypto symbols
      for (const auto& crypto : g_cryptos) {
        // Exit early if shutting down
        if (!g_running) break;

        // Generate mock market data
        auto payload = GenerateMockCryptoData(
          crypto, rng);
        // Serialize into message frame
        std::string msg = Message::Serialize(
          payload, MessageType::CRYPTO_UPDATE);
        // Send via multicast socket
        sock.SendMessage(msg);

        LOG_DEBUG("Sent CRYPTO_UPDATE: "
          + crypto.symbol + " @ "
          + std::to_string(
            payload["price"].get<double>()));
      } /* End crypto loop */
    } catch (const std::exception& e) {
      LOG_ERROR("Send error: "
        + std::string(e.what()));
    } /* End try-catch */

    // Sleep 30s in 1s increments
    for (int i = 0; i < 30 && g_running; ++i) {
      std::this_thread::sleep_for(
        std::chrono::seconds(1));
    } /* End sleep loop */
  } /* End main loop */
} /* End StreamData */

int main() { /* Program entry point */
  try { /* Top-level error guard */
    LOG_INFO("CryptoServer starting...");

    // Load JSON configuration file
    Config config = Config::LoadFromFile("config.json");
    // Get raw JSON reference
    const auto& json = config.GetJson();

    // Extract multicast settings
    const auto& mc = json["multicast"];
    // Read multicast group address
    std::string group = mc["group"].get<std::string>();
    // Read multicast port number
    uint16_t port = mc["port"].get<uint16_t>();

    // Read path to symbols file
    std::string symbolsFile =
      json["symbolsFile"].get<std::string>();
    // Load and prepare symbols
    LoadSymbols(symbolsFile, json);

    // Begin streaming market data
    StreamData(group, port);
  } catch (const std::exception& e) {
    LOG_ERROR("CryptoServer fatal: "
      + std::string(e.what()));
    return 1; /* Return error code */
  } /* End try-catch */

  return 0; /* Return success */
} /* End main */
