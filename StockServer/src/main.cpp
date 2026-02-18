/*!*****************************************************************************
\file    main.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: StockServer
\date    02/17/2026

\brief
  UDP multicast publisher for mock stock market data. Loads stock symbols
  from a text file, generates randomized price data, and publishes
  STOCK_UPDATE messages via multicast every 30 seconds. Functions include:

  - GenerateBasePrice
      Generates a deterministic base price for a symbol using a hash
      function, producing values between $20 and $1000.

  - LoadSymbols
      Reads stock ticker symbols from a text file and populates the global
      stock data vector with symbols and base prices.

  - GenerateMockStockData
      Generates a randomized JSON payload for a stock symbol including
      price, change, change percent, volume, high, low, and open values.

  - StreamData
      Main publishing loop that iterates over all stock symbols, generates
      mock data, serializes as STOCK_UPDATE messages, and sends via UDP
      multicast every 30 seconds.

  - main
      Loads configuration and symbol file, then starts the streaming loop.
*******************************************************************************/
// UDP socket wrapper for multicast publishing
#include "UdpSocket.h"
// Message serialization utilities
#include "Message.h"
// Configuration file loader
#include "Config.h"
// Logging macros for info, debug, error
#include "Logger.h"
#include <thread>              /* threading support */
#include <atomic>              /* atomic flag type */
#include <random>              /* RNG and distributions */
#include <chrono>              /* time utilities */
#include <vector>              /* dynamic array container */
#include <string>              /* string type */
#include <functional>          /* std::hash support */

using namespace Common;        /* Common namespace */

// global flag to control the streaming loop
static std::atomic<bool> g_running{ true };

struct StockData {             /* stock data record */
  std::string symbol;          /* ticker symbol */
  double basePrice;            /* base price value */
};                             /* end StockData */

// global vector of loaded stock data
static std::vector<StockData> g_stocks;

// generate a deterministic base price from symbol
static double GenerateBasePrice(
  const std::string& symbol) { /* symbol input */
  // hash the symbol string to a numeric value
  size_t h = std::hash<std::string>{}(symbol);
  // map hash to a price in range 20..1000
  return 20.0 + (h % 9800) / 10.0;
}

// load symbols from file into g_stocks
static void LoadSymbols(const std::string& path) {
  // read lines from the symbols file
  auto symbols = Config::LoadLines(path);
  if (symbols.empty()) {       /* no symbols found */
    LOG_WARNING(
      "No symbols loaded, using defaults");
    // use a hardcoded default symbol list
    symbols = {"AAPL","MSFT","GOOGL","AMZN","TSLA",
      "META","NVDA","AMD","INTC","NFLX"};
  }                            /* end if empty */
  // iterate over each loaded symbol
  for (const auto& sym : symbols) {
    // push symbol and its base price into g_stocks
    g_stocks.push_back(
      {sym, GenerateBasePrice(sym)});
  }                            /* end for loop */
  // log how many symbols were loaded
  LOG_INFO("Loaded " + std::to_string(g_stocks.size())
    + " stock symbols");
}

// generate randomized JSON stock data
nlohmann::json GenerateMockStockData(
  const StockData& stock,      /* stock record */
  std::mt19937& rng) {         /* RNG engine */
  // distribution for price change range
  std::uniform_real_distribution<double>
    changeDist(-5.0, 5.0);
  // distribution for volume range
  std::uniform_real_distribution<double>
    volumeDist(10000000.0, 80000000.0);
  // distribution for high-low spread
  std::uniform_real_distribution<double>
    spreadDist(0.5, 3.0);

  // sample a random price change
  double change = changeDist(rng);
  // compute current price from base + change
  double price = stock.basePrice + change;
  // compute change as a percentage of base
  double changePercent =
    (change / stock.basePrice) * 100.0;
  // sample a random spread value
  double spread = spreadDist(rng);
  // compute a randomized open price
  double open = stock.basePrice
    + changeDist(rng) * 0.5;

  nlohmann::json payload;      /* JSON output object */
  // set ticker symbol in payload
  payload["symbol"] = stock.symbol;
  // round price to two decimal places
  payload["price"] = std::round(price * 100) / 100;
  // round change to two decimal places
  payload["change"] = std::round(change * 100) / 100;
  // round change percent to two decimals
  payload["changePercent"] =
    std::round(changePercent * 100) / 100;
  // cast random volume to integer
  payload["volume"] =
    static_cast<int64_t>(volumeDist(rng));
  // compute daily high from price + spread
  payload["high"] =
    std::round((price + spread) * 100) / 100;
  // compute daily low from price - spread
  payload["low"] =
    std::round((price - spread) * 100) / 100;
  // round open price to two decimals
  payload["open"] = std::round(open * 100) / 100;

  return payload;              /* return JSON data */
}

// main loop: publish stock data via multicast
void StreamData(
  // multicast group and port parameters
  const std::string& group, uint16_t port) {
  // seed RNG from current steady clock time
  std::mt19937 rng(
    static_cast<unsigned>(
      std::chrono::steady_clock::now()
        .time_since_epoch().count()));

  UdpSocket sock;              /* create UDP socket */
  // configure multicast target address and port
  sock.SetMulticastTarget(group, port);

  // log the multicast publishing endpoint
  LOG_INFO("Publishing STOCK_UPDATE via multicast "
    + group + ":" + std::to_string(port));

  while (g_running) {          /* main send loop */
    try {                      /* begin try block */
      // iterate over all loaded stocks
      for (const auto& stock : g_stocks) {
        if (!g_running) break; /* exit if stopped */

        // generate mock data for this stock
        auto payload = GenerateMockStockData(
          stock, rng);
        // serialize payload as STOCK_UPDATE message
        std::string msg = Message::Serialize(
          payload, MessageType::STOCK_UPDATE);
        sock.SendMessage(msg); /* send via UDP */

        // log the symbol and price sent
        LOG_DEBUG("Sent STOCK_UPDATE: "
          + stock.symbol + " @ "
          + std::to_string(
            payload["price"].get<double>()));
      }                        /* end for loop */
    } catch (const std::exception& e) {
      // log any send errors that occur
      LOG_ERROR("Send error: "
        + std::string(e.what()));
    }                          /* end catch block */

    // sleep 30 seconds in 1-second increments
    for (int i = 0; i < 30 && g_running; ++i) {
      std::this_thread::sleep_for(
        std::chrono::seconds(1));
    }                          /* end sleep loop */
  }                            /* end while loop */
}

int main() {                   /* program entry */
  try {                        /* begin try block */
    // log server startup message
    LOG_INFO("StockServer starting...");

    // load configuration from JSON file
    Config config = Config::LoadFromFile(
      "config.json");
    // get the parsed JSON object
    const auto& json = config.GetJson();

    // extract multicast settings section
    const auto& mc = json["multicast"];
    // read multicast group address
    std::string group =
      mc["group"].get<std::string>();
    // read multicast port number
    uint16_t port = mc["port"].get<uint16_t>();

    // read the symbols file path from config
    std::string symbolsFile =
      json["symbolsFile"].get<std::string>();
    LoadSymbols(symbolsFile);  /* load symbols */

    StreamData(group, port);   /* start streaming */
  } catch (const std::exception& e) {
    // log fatal errors and exit with code 1
    LOG_ERROR("StockServer fatal: "
      + std::string(e.what()));
    return 1;                  /* return failure */
  }                            /* end catch block */

  return 0;                    /* return success */
}
