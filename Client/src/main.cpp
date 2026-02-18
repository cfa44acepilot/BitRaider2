/*!*****************************************************************************
\file    main.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Client
\date    02/17/2026

\brief
  Interactive console client that connects to the ChatServer and
  SubscriptionServer via TCP. Provides a scrolling message area with a
  fixed input line using the Win32 Console API. Supports command-line
  arguments for initial feed filtering and runtime commands for chat,
  subscription management, and unsubscription. Functions include:

  - InitConsoleUI
      Initializes the Win32 console, clears the screen, draws the separator
      line, and positions the input prompt.

  - RedrawInputLine
      Redraws the prompt and current input buffer on the input row. Must be
      called with g_consoleMutex held.

  - DisplayMessage
      Thread-safely scrolls the message area up and writes a new message on
      the bottom line, then restores the input cursor.

  - Split
      Splits a string by a delimiter character and returns non-empty tokens.

  - ConnectWithBackoff
      Attempts to connect a TcpSocket to a host with exponential backoff
      (1s, 2s, 4s, ... up to 30s) until success or shutdown.

  - SendSubscription
      Builds a SUBSCRIBE message from the current feed flags and symbol
      filters, then sends it to the SubscriptionServer. Includes both
      base and -USD forms for crypto symbols.

  - ChatReceiveThread
      Background thread that maintains the ChatServer connection and
      displays incoming CHAT_BROADCAST messages.

  - SubReceiveThread
      Background thread that maintains the SubscriptionServer connection,
      sends the initial subscription, and displays filtered STOCK_UPDATE
      and CRYPTO_UPDATE messages.

  - ProcessCommand
      Parses and executes user commands: /chat, /subscribe, /unsubscribe,
      and /quit.

  - ConsoleInputThread
      Reads character-by-character input via _getch(), builds the input
      buffer, and dispatches completed lines to ProcessCommand.

  - main
      Parses --stocks and --crypto command-line arguments, loads config,
      assigns a random username, initializes the UI, and starts the chat,
      subscription, and input threads.
*******************************************************************************/
#include "TcpSocket.h" /* TCP socket wrapper */
#include "Message.h" /* message serialization */
#include "Config.h" /* config file loader */
#include "Logger.h" /* logging utilities */

#ifndef WIN32_LEAN_AND_MEAN /* avoid extra headers */
#define WIN32_LEAN_AND_MEAN /* minimize windows.h */
#endif
#include <windows.h> /* Win32 console API */
#include <conio.h> /* _getch for raw input */

#include <thread> /* std::thread support */
#include <mutex> /* std::mutex support */
#include <atomic> /* std::atomic support */
#include <iostream> /* standard I/O streams */
#include <string> /* std::string class */
#include <sstream> /* string stream parsing */
#include <vector> /* std::vector container */
#include <set> /* std::set container */
#include <chrono> /* time utilities */
#include <algorithm> /* std::min and others */
#include <iomanip> /* output formatting */
#include <random> /* random number gen */

using namespace Common; /* Common namespace */

// ── Console UI ──────────────────────────────────

static HANDLE g_hConsole; /* console handle */
static std::mutex g_consoleMutex; /* UI lock */
static SHORT g_width; /* console width */
static SHORT g_height; /* console height */
static SHORT g_msgBottom;   // last row of msg area
static SHORT g_sepRow;      // separator row
static SHORT g_inputRow;    // input row
static std::string g_inputBuf; /* typed text */
static std::string g_prompt = "> "; /* prompt str */

// InitConsoleUI sets up the Win32 console display
void InitConsoleUI() {
  // Get the standard output handle
  g_hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

  // Hide cursor blinking
  CONSOLE_CURSOR_INFO ci; /* cursor info struct */
  GetConsoleCursorInfo(g_hConsole, &ci);/* read it */
  ci.bVisible = TRUE; /* keep cursor visible */
  ci.dwSize = 25; /* set cursor size pct */
  SetConsoleCursorInfo(g_hConsole, &ci);/* apply */

  // Query current console buffer dimensions
  CONSOLE_SCREEN_BUFFER_INFO csbi;
  GetConsoleScreenBufferInfo(g_hConsole, &csbi);
  g_width = csbi.srWindow.Right /* calc width */
    - csbi.srWindow.Left + 1;
  g_height = csbi.srWindow.Bottom /* calc height */
    - csbi.srWindow.Top + 1;

  g_sepRow = g_height - 3; /* separator row */
  g_inputRow = g_height - 2; /* input row */
  g_msgBottom = g_sepRow - 1; /* msg area bottom */

  // Clear screen
  DWORD written; /* chars written out */
  COORD origin = { 0, 0 }; /* top-left corner */
  // Fill entire console with spaces
  FillConsoleOutputCharacterA(g_hConsole, ' ',
    g_width * g_height, origin, &written);
  // Reset all character attributes to default
  FillConsoleOutputAttribute(g_hConsole, 7,
    g_width * g_height, origin, &written);
  // Move cursor to the origin position
  SetConsoleCursorPosition(g_hConsole, origin);

  // Draw separator
  COORD sepPos = { 0, g_sepRow }; /* sep position */
  std::string sep(g_width, '-'); /* dashes line */
  // Move cursor to separator row
  SetConsoleCursorPosition(g_hConsole, sepPos);
  DWORD w; /* bytes written */
  // Write the separator dashes to console
  WriteConsoleA(g_hConsole, sep.c_str(),
    static_cast<DWORD>(sep.size()), &w, nullptr);

  // Draw prompt
  COORD promptPos = { 0, g_inputRow };/* prompt loc */
  // Move cursor to the input row
  SetConsoleCursorPosition(g_hConsole, promptPos);
  // Write the prompt string to console
  WriteConsoleA(g_hConsole, g_prompt.c_str(),
    static_cast<DWORD>(g_prompt.size()), &w, nullptr);
}

// RedrawInputLine refreshes the prompt and input
void RedrawInputLine() {
  // Must be called with g_consoleMutex held
  COORD pos = { 0, g_inputRow }; /* input row pos */
  DWORD written; /* chars written count */

  // Clear the input row
  // Fill row with spaces to erase old text
  FillConsoleOutputCharacterA(g_hConsole, ' ',
    g_width, pos, &written);
  // Reset attributes on the input row
  FillConsoleOutputAttribute(g_hConsole, 7,
    g_width, pos, &written);

  // Write prompt + current input
  // Move cursor to start of input row
  SetConsoleCursorPosition(g_hConsole, pos);
  // Combine prompt and user input text
  std::string display = g_prompt + g_inputBuf;
  // Truncate display if it exceeds console width
  if (static_cast<SHORT>(display.size()) > g_width)
    display = display.substr(0, g_width);
  DWORD w; /* write count output */
  // Write the combined prompt and input to console
  WriteConsoleA(g_hConsole, display.c_str(),
    static_cast<DWORD>(display.size()), &w, nullptr);

  // Position cursor after text
  // Calculate cursor x from prompt and input lengths
  SHORT cx = static_cast<SHORT>(
    g_prompt.size() + g_inputBuf.size());
  // Clamp cursor to console width
  if (cx >= g_width) cx = g_width - 1;
  COORD curPos = { cx, g_inputRow };/* cursor pos */
  // Set cursor to the calculated position
  SetConsoleCursorPosition(g_hConsole, curPos);
}

void DisplayMessage(const std::string& msg) {
  std::lock_guard<std::mutex> lock(g_consoleMutex);

  // Scroll the message area up by 1 line
  SMALL_RECT scrollRect;
  scrollRect.Left = 0;
  scrollRect.Top = 1;
  scrollRect.Right = g_width - 1;
  scrollRect.Bottom = g_msgBottom;

  COORD dest = { 0, 0 };
  CHAR_INFO fill;
  fill.Char.AsciiChar = ' ';
  fill.Attributes = 7;

  ScrollConsoleScreenBufferA(g_hConsole,
    &scrollRect, nullptr, dest, &fill);

  // Write new message on the bottom line of msg area
  COORD msgPos = { 0, g_msgBottom };
  DWORD written;
  FillConsoleOutputCharacterA(g_hConsole, ' ',
    g_width, msgPos, &written);
  SetConsoleCursorPosition(g_hConsole, msgPos);

  std::string line = msg;
  if (static_cast<SHORT>(line.size()) > g_width)
    line = line.substr(0, g_width);
  DWORD w;
  WriteConsoleA(g_hConsole, line.c_str(),
    static_cast<DWORD>(line.size()), &w, nullptr);

  // Restore input line cursor
  RedrawInputLine();
}

// ── Networking ──────────────────────────────────

static std::atomic<bool> g_running{ true };
static std::mutex g_chatMutex;
static std::mutex g_subMutex;
static TcpSocket* g_chatSocket = nullptr;
static TcpSocket* g_subSocket = nullptr;

static std::set<std::string> g_localStockFilter;
static std::set<std::string> g_localCryptoFilter;
static bool g_subscribedStocks = true;
static bool g_subscribedCrypto = true;
static std::mutex g_filterMutex;

std::vector<std::string> Split(
  const std::string& str, char delim) {
  std::vector<std::string> tokens;
  std::istringstream stream(str);
  std::string token;
  while (std::getline(stream, token, delim)) {
    if (!token.empty()) {
      tokens.push_back(token);
    }
  }
  return tokens;
}

void ConnectWithBackoff(
  TcpSocket& sock,
  const std::string& host,
  uint16_t port,
  const std::string& name) {
  int delay = 1;
  while (g_running) {
    try {
      sock = TcpSocket();
      sock.Connect(host, port);
      DisplayMessage("[SYS] Connected to " + name);
      return;
    } catch (const std::exception& e) {
      DisplayMessage("[SYS] Connecting to " + name
        + "... (retry in "
        + std::to_string(delay) + "s)");
      for (int i = 0;
        i < delay && g_running; ++i) {
        std::this_thread::sleep_for(
          std::chrono::seconds(1));
      }
      delay = (std::min)(delay * 2, 30);
    }
  }
}

void SendSubscription() {
  nlohmann::json payload;
  nlohmann::json feeds = nlohmann::json::array();
  nlohmann::json filters = nlohmann::json::object();

  std::lock_guard<std::mutex> lock(g_filterMutex);

  if (g_subscribedStocks) {
    feeds.push_back("stocks");
    if (!g_localStockFilter.empty()) {
      std::vector<std::string> syms(
        g_localStockFilter.begin(),
        g_localStockFilter.end());
      filters["stocks"]["symbols"] = syms;
    }
  }

  if (g_subscribedCrypto) {
    feeds.push_back("crypto");
    if (!g_localCryptoFilter.empty()) {
      std::vector<std::string> syms;
      for (const auto& s : g_localCryptoFilter) {
        syms.push_back(s);
        // Also send BTC-USD form so the server
        // can match either format
        if (s.find("-USD") == std::string::npos)
          syms.push_back(s + "-USD");
      }
      filters["crypto"]["symbols"] = syms;
    }
  }

  if (feeds.empty()) return;

  payload["feeds"] = feeds;
  payload["filters"] = filters;

  std::string msg = Message::Serialize(
    payload, MessageType::SUBSCRIBE);

  TcpSocket* sock = nullptr;
  {
    std::lock_guard<std::mutex> lock(g_subMutex);
    if (g_subSocket && g_subSocket->IsValid())
      sock = g_subSocket;
  }
  if (sock) {
    try {
      sock->SendMessage(msg);
    } catch (const std::exception& e) {
      DisplayMessage(
        "[ERROR] Failed to send subscription: "
        + std::string(e.what()));
    }
  }
}

void ChatReceiveThread(
  const std::string& host, uint16_t port) {
  while (g_running) {
    {
      std::lock_guard<std::mutex> lock(g_chatMutex);
      if (!g_chatSocket
        || !g_chatSocket->IsValid()) {
        auto* sock = new TcpSocket();
        ConnectWithBackoff(*sock, host, port,
          "ChatServer");
        delete g_chatSocket;
        g_chatSocket = sock;
      }
    }

    while (g_running) {
      try {
        TcpSocket* sock = nullptr;
        {
          std::lock_guard<std::mutex> lock(
            g_chatMutex);
          if (!g_chatSocket
            || !g_chatSocket->IsValid())
            break;
          sock = g_chatSocket;
        }

        auto msg = sock->ReceiveMessage();

        if (!msg.has_value()) {
          DisplayMessage(
            "[SYS] ChatServer connection lost");
          std::lock_guard<std::mutex> lock(
            g_chatMutex);
          g_chatSocket->Close();
          break;
        }

        auto [type, payload] =
          Message::Deserialize(msg.value());

        if (type == MessageType::CHAT_BROADCAST) {
          std::string from =
            payload.value("from", "unknown");
          std::string message =
            payload.value("message", "");
          DisplayMessage(
            "[CHAT] " + from + ": " + message);
        }
      } catch (const std::exception& e) {
        DisplayMessage("[SYS] Chat error: "
          + std::string(e.what()));
        std::lock_guard<std::mutex> lock(
          g_chatMutex);
        if (g_chatSocket)
          g_chatSocket->Close();
        break;
      }
    }
  }
}

void SubReceiveThread(
  const std::string& host, uint16_t port) {
  while (g_running) {
    {
      std::lock_guard<std::mutex> lock(g_subMutex);
      if (!g_subSocket
        || !g_subSocket->IsValid()) {
        auto* sock = new TcpSocket();
        ConnectWithBackoff(*sock, host, port,
          "SubscriptionServer");
        delete g_subSocket;
        g_subSocket = sock;
      }
    }

    SendSubscription();

    while (g_running) {
      try {
        TcpSocket* sock = nullptr;
        {
          std::lock_guard<std::mutex> lock(
            g_subMutex);
          if (!g_subSocket
            || !g_subSocket->IsValid())
            break;
          sock = g_subSocket;
        }

        auto msg = sock->ReceiveMessage();

        if (!msg.has_value()) {
          DisplayMessage(
            "[SYS] SubscriptionServer "
            "connection lost");
          std::lock_guard<std::mutex> lock(
            g_subMutex);
          g_subSocket->Close();
          break;
        }

        auto [type, payload] =
          Message::Deserialize(msg.value());

        if (type == MessageType::SUBSCRIBE_ACK) {
          DisplayMessage(
            "[SUB] Subscription confirmed");
          continue;
        }

        std::string symbol =
          payload.value("symbol", "");

        {
          std::lock_guard<std::mutex> lock(
            g_filterMutex);

          if (type == MessageType::STOCK_UPDATE) {
            if (!g_subscribedStocks)
              continue;
            if (!g_localStockFilter.empty()
              && !g_localStockFilter.count(symbol))
              continue;

            double price =
              payload.value("price", 0.0);
            double change =
              payload.value("change", 0.0);
            double pct =
              payload.value("changePercent", 0.0);
            std::ostringstream oss;
            oss << "[STOCK] " << symbol
              << "  $" << std::fixed
              << std::setprecision(2) << price
              << "  " << (change >= 0 ? "+" : "")
              << change << " (" << pct << "%)";
            DisplayMessage(oss.str());

          } else if (
            type == MessageType::CRYPTO_UPDATE) {
            if (!g_subscribedCrypto)
              continue;
            if (!g_localCryptoFilter.empty()) {
              // Match BTC against BTC-USD
              std::string base = symbol;
              auto pos = base.find("-USD");
              if (pos != std::string::npos)
                base = base.substr(0, pos);
              if (!g_localCryptoFilter.count(symbol)
                && !g_localCryptoFilter.count(base))
                continue;
            }

            double price =
              payload.value("price", 0.0);
            double change =
              payload.value("change", 0.0);
            double pct =
              payload.value("changePercent", 0.0);
            std::ostringstream oss;
            oss << "[CRYPTO] " << symbol
              << "  $" << std::fixed
              << std::setprecision(2) << price
              << "  " << (change >= 0 ? "+" : "")
              << change << " (" << pct << "%)";
            DisplayMessage(oss.str());
          }
        }
      } catch (const std::exception& e) {
        DisplayMessage("[SYS] Sub error: "
          + std::string(e.what()));
        std::lock_guard<std::mutex> lock(g_subMutex);
        if (g_subSocket)
          g_subSocket->Close();
        break;
      }
    }
  }
}

void ProcessCommand(const std::string& line,
  const std::string& username) {
  if (line.empty()) return;

  if (line == "/quit") {
    g_running = false;
    return;
  }

  if (line.rfind("/chat ", 0) == 0) {
    std::string message = line.substr(6);
    nlohmann::json payload;
    payload["from"] = username;
    payload["message"] = message;

    std::string msg = Message::Serialize(
      payload, MessageType::CHAT_MESSAGE);

    TcpSocket* sock = nullptr;
    {
      std::lock_guard<std::mutex> lock(g_chatMutex);
      if (g_chatSocket
        && g_chatSocket->IsValid())
        sock = g_chatSocket;
    }
    if (sock) {
      try {
        sock->SendMessage(msg);
        DisplayMessage("[YOU] " + message);
      } catch (const std::exception& e) {
        DisplayMessage(
          "[ERROR] Failed to send chat: "
          + std::string(e.what()));
      }
    } else {
      DisplayMessage(
        "[ERROR] Not connected to ChatServer");
    }

  } else if (
    line.rfind("/subscribe ", 0) == 0) {
    std::string rest = line.substr(11);
    auto parts = Split(rest, ' ');
    if (parts.size() >= 2) {
      std::string feedType = parts[0];
      auto symbols = Split(parts[1], ',');

      {
        std::lock_guard<std::mutex> lock(
          g_filterMutex);
        if (feedType == "stocks") {
          g_subscribedStocks = true;
          g_localStockFilter.clear();
          for (const auto& s : symbols)
            g_localStockFilter.insert(s);
          DisplayMessage(
            "[SUB] Stock filter updated: "
            + parts[1]);
        } else if (feedType == "crypto") {
          g_subscribedCrypto = true;
          g_localCryptoFilter.clear();
          for (const auto& s : symbols)
            g_localCryptoFilter.insert(s);
          DisplayMessage(
            "[SUB] Crypto filter updated: "
            + parts[1]);
        }
      }

      SendSubscription();
    } else {
      DisplayMessage(
        "Usage: /subscribe stocks AAPL,MSFT");
    }

  } else if (
    line.rfind("/unsubscribe ", 0) == 0) {
    std::string feedType = line.substr(13);

    {
      std::lock_guard<std::mutex> lock(
        g_filterMutex);
      if (feedType == "stocks") {
        g_subscribedStocks = false;
        g_localStockFilter.clear();
        DisplayMessage(
          "[SUB] Unsubscribed from stocks");
      } else if (feedType == "crypto") {
        g_subscribedCrypto = false;
        g_localCryptoFilter.clear();
        DisplayMessage(
          "[SUB] Unsubscribed from crypto");
      } else if (feedType == "all") {
        g_subscribedStocks = false;
        g_subscribedCrypto = false;
        g_localStockFilter.clear();
        g_localCryptoFilter.clear();
        DisplayMessage(
          "[SUB] Unsubscribed from all feeds");
      } else {
        DisplayMessage(
          "Usage: /unsubscribe stocks|crypto|all");
        return;
      }
    }

    SendSubscription();

  } else {
    DisplayMessage(
      "Unknown command. Type /quit to exit.");
  }
}

void ConsoleInputThread(
  const std::string& username) {
  while (g_running) {
    int ch = _getch();

    if (ch == '\r' || ch == '\n') {
      std::string line;
      {
        std::lock_guard<std::mutex> lock(
          g_consoleMutex);
        line = g_inputBuf;
        g_inputBuf.clear();
        RedrawInputLine();
      }
      ProcessCommand(line, username);

    } else if (ch == '\b' || ch == 127) {
      std::lock_guard<std::mutex> lock(
        g_consoleMutex);
      if (!g_inputBuf.empty()) {
        g_inputBuf.pop_back();
        RedrawInputLine();
      }

    } else if (ch == 27) {
      // Escape - clear input
      std::lock_guard<std::mutex> lock(
        g_consoleMutex);
      g_inputBuf.clear();
      RedrawInputLine();

    } else if (ch == 0 || ch == 0xE0) {
      // Special key (arrows etc) - consume next byte
      _getch();

    } else if (ch >= 32 && ch < 127) {
      std::lock_guard<std::mutex> lock(
        g_consoleMutex);
      g_inputBuf += static_cast<char>(ch);
      RedrawInputLine();
    }
  }
}

int main(int argc, char* argv[]) {
  try {
    // Parse command-line args:
    //   --stocks SYM,SYM  --crypto SYM,SYM
    std::vector<std::string> initStocks;
    std::vector<std::string> initCrypto;

    for (int i = 1; i < argc; ++i) {
      std::string arg = argv[i];
      if (arg == "--stocks" && i + 1 < argc) {
        initStocks = Split(argv[++i], ',');
      } else if (arg == "--crypto"
        && i + 1 < argc) {
        initCrypto = Split(argv[++i], ',');
      }
    }

    // Apply initial filters and feed flags
    {
      std::lock_guard<std::mutex> lock(
        g_filterMutex);

      // If either flag is given, only subscribe
      // to the feeds explicitly requested
      if (!initStocks.empty()
        || !initCrypto.empty()) {
        g_subscribedStocks = !initStocks.empty();
        g_subscribedCrypto = !initCrypto.empty();
      }

      for (const auto& s : initStocks)
        g_localStockFilter.insert(s);
      for (const auto& s : initCrypto)
        g_localCryptoFilter.insert(s);
    }

    Config config = Config::LoadFromFile("config.json");
    const auto& json = config.GetJson();

    const auto& cs = json["chatServer"];
    std::string chatHost =
      cs["host"].get<std::string>();
    uint16_t chatPort =
      cs["port"].get<uint16_t>();

    const auto& ss = json["subscriptionServer"];
    std::string subHost =
      ss["host"].get<std::string>();
    uint16_t subPort =
      ss["port"].get<uint16_t>();

    std::string namesFile =
      json["namesFile"].get<std::string>();
    auto names = Config::LoadLines(namesFile);
    std::string username;
    if (!names.empty()) {
      std::mt19937 rng(static_cast<unsigned>(
        std::chrono::steady_clock::now()
          .time_since_epoch().count()));
      std::uniform_int_distribution<size_t>
        dist(0, names.size() - 1);
      username = names[dist(rng)];
    } else {
      username = "anonymous";
    }

    InitConsoleUI();

    DisplayMessage("Welcome, " + username + "!");
    DisplayMessage(
      "/chat <msg>  /subscribe stocks SYM,SYM"
      "  /subscribe crypto SYM,SYM");
    DisplayMessage(
      "/unsubscribe stocks|crypto|all  /quit");

    if (!initStocks.empty()) {
      std::string list;
      for (const auto& s : initStocks) {
        if (!list.empty()) list += ",";
        list += s;
      }
      DisplayMessage(
        "[SUB] Stock filter (cmdline): " + list);
    }
    if (!initCrypto.empty()) {
      std::string list;
      for (const auto& s : initCrypto) {
        if (!list.empty()) list += ",";
        list += s;
      }
      DisplayMessage(
        "[SUB] Crypto filter (cmdline): " + list);
    }

    DisplayMessage("");

    std::thread chatThread(
      ChatReceiveThread, chatHost, chatPort);
    std::thread subThread(
      SubReceiveThread, subHost, subPort);

    ConsoleInputThread(username);

    g_running = false;

    {
      std::lock_guard<std::mutex> lock(g_chatMutex);
      if (g_chatSocket) g_chatSocket->Close();
    }
    {
      std::lock_guard<std::mutex> lock(g_subMutex);
      if (g_subSocket) g_subSocket->Close();
    }

    if (chatThread.joinable()) chatThread.join();
    if (subThread.joinable()) subThread.join();

    delete g_chatSocket;
    delete g_subSocket;

  } catch (const std::exception& e) {
    LOG_ERROR("Client fatal: "
      + std::string(e.what()));
    return 1;
  }

  return 0;
}
