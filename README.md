# BitRaider2 - Distributed Stock/Crypto Subscription & Chat System

A multi-server system with real-time stock and crypto data feeds plus group chat. Data servers publish via UDP multicast; clients connect over TCP.

## Architecture

```
                       UDP multicast 239.1.1.1:8001
+-------------+  ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
| StockServer |--->                                        \
+-------------+     (fire & forget)          +---------------------+     +--------+
                                             | SubscriptionServer  |---->|        |
+-------------+     (fire & forget)          |  UDP recv :8001     |     | Client |
| CryptoServer|--->                          |  TCP clients :8001  |<----|        |
+-------------+  ~~~~~~~~~~~~~~~~~~~~~~~~~~~/+---------------------+     +--------+

                    +---------------------+     +--------+
                    |    ChatServer       |<--->| Client |
                    |   TCP :8002         |     |        |
                    +---------------------+     +--------+
```

- **StockServer** - Publishes mock stock data every 30s via UDP multicast for symbols loaded from `stock_symbols.txt` (100 tickers)
- **CryptoServer** - Publishes mock crypto data every 30s via UDP multicast for symbols loaded from `crypto_symbols.txt` (100 tickers). Falls back to `defaultSymbols` in `config.json` if the symbols file is missing.
- **SubscriptionServer** - Joins multicast group to receive data, accepts TCP clients on port 8001, forwards filtered data to subscribers
- **ChatServer** (TCP port 8002) - Routes chat messages between connected clients
- **Client** - Connects via TCP to ChatServer and SubscriptionServer. Randomly assigns a name from `client_names.txt`

## Building

1. Open `BitRaider2.sln` in Visual Studio 2022
2. Set configuration to **Debug | x64**
3. Build Solution (Ctrl+Shift+B)

All binaries output to `bin\Debug\` (or `bin\Release\`).

## Launching

StockServer and CryptoServer use UDP multicast, so they don't require SubscriptionServer to be running first. However, SubscriptionServer must be up before clients connect.

Recommended start order:

```
1. SubscriptionServer   (must be up before Clients connect)
2. ChatServer           (must be up before Clients connect)
3. StockServer          (publishes to multicast immediately, no connection needed)
4. CryptoServer         (publishes to multicast immediately, no connection needed)
5. Client(s)            (connects to ChatServer and SubscriptionServer via TCP)
```

### Manual Launch

Open separate terminals for each and run from the project directories (where config.json lives):

```bat
cd SubscriptionServer && ..\bin\Debug\SubscriptionServer.exe
cd ChatServer         && ..\bin\Debug\ChatServer.exe
cd StockServer        && ..\bin\Debug\StockServer.exe
cd CryptoServer       && ..\bin\Debug\CryptoServer.exe
cd Client             && ..\bin\Debug\Client.exe
```

### Quick Launch

Use the included batch files:

```bat
launch.bat        :: Starts all servers + 3 clients with pre-configured filters
kill_all.bat      :: Kills all running instances
```

The default `launch.bat` starts:
- **Client 1** - Stocks only (NVDA, GOOGL, AMZN, MSFT, TSLA, MSTR)
- **Client 2** - Crypto only (BTC, SOL, ETH)
- **Client 3** - Both stocks and crypto filtered

## Command-Line Arguments

The client accepts optional arguments to set initial feed subscriptions:

| Argument | Description |
|---|---|
| `--stocks SYM,SYM,...` | Subscribe to stocks and filter to the listed symbols |
| `--crypto SYM,SYM,...` | Subscribe to crypto and filter to the listed symbols |

If neither flag is provided, the client subscribes to all feeds with no filters.

### Examples

```bat
:: Subscribe to stocks only - 3 symbols
Client.exe --stocks NVDA,TSLA,AMZN

:: Subscribe to crypto only - 2 symbols
Client.exe --crypto BTC,ETH

:: Subscribe to both with filters
Client.exe --stocks NVDA,GOOGL,MSFT --crypto BTC,SOL,ETH

:: Subscribe to everything (no filters)
Client.exe
```

## Client Commands

All commands are typed in the client's input line and executed by pressing Enter.

### Chat

| Command | Description |
|---|---|
| `/chat <message>` | Send a chat message to all connected clients |

**Examples:**
```
/chat hello everyone!
/chat anyone watching NVDA today?
/chat The Emperor protects!
```

Output on the sending client:
```
[YOU] hello everyone!
```

Output on all other clients:
```
[CHAT] Sanguinius: hello everyone!
```

### Subscribe

| Command | Description |
|---|---|
| `/subscribe stocks SYM,SYM,...` | Set stock filter to specific symbols (replaces current filter) |
| `/subscribe crypto SYM,SYM,...` | Set crypto filter to specific symbols (replaces current filter) |

Each `/subscribe` command **replaces** the entire filter for that feed type. To add a symbol, re-list all the symbols you want.

**Examples:**
```
/subscribe stocks NVDA,TSLA,AMZN
```
```
[SUB] Stock filter updated: NVDA,TSLA,AMZN
[STOCK] NVDA   $542.10  +2.10 (0.39%)
[STOCK] TSLA   $246.80  +1.80 (0.73%)
[STOCK] AMZN   $185.20  -0.40 (-0.22%)
```

```
/subscribe crypto BTC,ETH,SOL
```
```
[SUB] Crypto filter updated: BTC,ETH,SOL
[CRYPTO] BTC-USD   $43312.50  +62.00 (0.14%)
[CRYPTO] ETH-USD   $2355.10   +5.10 (0.22%)
[CRYPTO] SOL-USD   $108.40    -1.20 (-1.10%)
```

**Adding a symbol** - you must include all existing symbols plus the new one:
```
/subscribe stocks NVDA,TSLA,AMZN,AMD
```

**Switching to different symbols entirely:**
```
/subscribe stocks AAPL,MSFT,GOOGL
```

### Unsubscribe

| Command | Description |
|---|---|
| `/unsubscribe stocks` | Unsubscribe from stock feed entirely |
| `/unsubscribe crypto` | Unsubscribe from crypto feed entirely |
| `/unsubscribe all` | Unsubscribe from all feeds |

**Examples:**
```
/unsubscribe stocks
```
```
[SUB] Unsubscribed from stocks
```

```
/unsubscribe crypto
```
```
[SUB] Unsubscribed from crypto
```

```
/unsubscribe all
```
```
[SUB] Unsubscribed from all feeds
```

After unsubscribing, use `/subscribe` to re-enable a feed with new filters.

### Quit

| Command | Description |
|---|---|
| `/quit` | Disconnect from all servers and exit the client |

## Command Reference (Quick)

| Command | Example | Description |
|---|---|---|
| `/chat <msg>` | `/chat hello!` | Send chat to all clients |
| `/subscribe stocks` | `/subscribe stocks NVDA,TSLA` | Filter stocks to symbols |
| `/subscribe crypto` | `/subscribe crypto BTC,ETH` | Filter crypto to symbols |
| `/unsubscribe stocks` | `/unsubscribe stocks` | Stop receiving stocks |
| `/unsubscribe crypto` | `/unsubscribe crypto` | Stop receiving crypto |
| `/unsubscribe all` | `/unsubscribe all` | Stop receiving all feeds |
| `/quit` | `/quit` | Exit the client |

## Crypto Symbol Note

CryptoServer appends `-USD` to all symbols (e.g. `BTC` becomes `BTC-USD`). When subscribing, you can use either format - the client handles both:

```
/subscribe crypto BTC,ETH,SOL
```

The output will display the full ticker:
```
[CRYPTO] BTC-USD  $43312.50  +62.00 (0.14%)
```

## Data Files

| File | Contents |
|---|---|
| `stock_symbols.txt` | 100 stock tickers (AAPL, MSFT, NVDA, ...) |
| `crypto_symbols.txt` | 100 crypto tickers (BTC, ETH, SOL, ...) |
| `client_names.txt` | 20 client display names |

Edit these files to add/remove symbols or names. Servers and clients load them on startup.

Data is currently mock/random. The servers generate realistic-looking prices with random fluctuations every 30 seconds.

## Configuration

Each project has a `config.json` in its directory:

| File | Settings |
|---|---|
| `ChatServer/config.json` | `port` |
| `SubscriptionServer/config.json` | `port`, `multicast.group`, `multicast.port` |
| `StockServer/config.json` | `multicast.group`, `multicast.port`, `symbolsFile` |
| `CryptoServer/config.json` | `multicast.group`, `multicast.port`, `symbolsFile`, `defaultSymbols` |
| `Client/config.json` | `chatServer.host/port`, `subscriptionServer.host/port`, `namesFile` |

## Network Protocol

### Data Feeds (StockServer / CryptoServer -> SubscriptionServer)
UDP multicast datagrams on group `239.1.1.1` port `8001`. Each datagram is a single JSON message (no length prefix).

### Client Connections (Client <-> ChatServer, Client <-> SubscriptionServer)
TCP with 4-byte length-prefixed framing:
```
[4 bytes: payload length in network byte order][JSON payload]
```

### JSON Envelope
```json
{
  "type": "MESSAGE_TYPE",
  "timestamp": 1707764400000,
  "payload": { ... }
}
```

### Message Types

| Type | Direction | Description |
|---|---|---|
| `STOCK_UPDATE` | Server -> Client | Stock price update |
| `CRYPTO_UPDATE` | Server -> Client | Crypto price update |
| `SUBSCRIBE` | Client -> Server | Subscribe to feeds with optional filters |
| `SUBSCRIBE_ACK` | Server -> Client | Subscription confirmation |
| `CHAT_MESSAGE` | Client -> Server | Chat message from client |
| `CHAT_BROADCAST` | Server -> Client | Chat message broadcast to all clients |

## Reconnection

- **StockServer / CryptoServer**: No reconnection needed (UDP multicast, fire-and-forget)
- **Client**: Exponential backoff for TCP connections (1s, 2s, 4s, 8s, ... max 30s)
