# Multi-threaded Order Matching Engine & Trading Simulator

A high-performance C++ trading engine with multi-threaded architecture, real-time P&L tracking, and comprehensive risk management framework.

## Features

### Core Architecture
- **Multi-threaded Design**: Separate threads for market data feeds and real-time monitoring
- **Price-Time Priority Matching**: FIFO order matching with best price execution
- **Thread-Safe Operations**: Mutex-protected order books, portfolios, and risk controls

### Trading Capabilities
- **Multiple Order Types**: Market, Limit, Stop, and Stop-Limit orders
- **Multi-Symbol Support**: Simultaneous trading across multiple instruments (AAPL, GOOGL, MSFT, TSLA, AMZN)
- **Real-time Market Data**: Continuous price updates via simulated market feed
- **Multiple Client Accounts**: Independent portfolio management for each trader

### Portfolio Management
- **Real-time P&L Tracking**: Continuous calculation of realized and unrealized P&L
- **Position Monitoring**: Track holdings across all symbols with average cost basis
- **Performance Metrics**: Portfolio value, returns, and position-level P&L

### Risk Management Framework
- **Pre-trade Validation**: Comprehensive order checks before execution
- **Position Limits**: Maximum position value ($50,000 per symbol)
- **Loss Controls**: Daily loss limit ($10,000) with automatic blocking
- **Order Limits**: Maximum order value ($25,000) and quantity (1,000 shares)
- **Rate Limiting**: Maximum 20 orders per minute per client
- **Balance Requirements**: Minimum account balance ($5,000)

## Building
```bash
# Using Make
make
./main

# Or compile directly
g++ -std=c++17 -O2 -Wall -Wextra -pthread main.cpp -o main
./main
```

## Usage

### Automatic Simulation
The engine starts with a comprehensive simulation demonstrating:
- Multi-symbol order flow
- Real-time price updates
- Portfolio P&L tracking
- Risk limit enforcement
- Order matching across price levels

### Interactive Trading Mode

After the simulation, enter commands to trade manually:

**Limit Orders:**
```bash
buy AAPL 100 150.00 Trader1
sell GOOGL 50 2505.00 Trader2
```

**Market Orders:**
```bash
market_buy MSFT 75 HFT_Firm
market_sell TSLA 30 RetailTrader1
```

**System Commands:**
```bash
status      # View current market prices and order book depth
portfolio   # View all portfolios with real-time P&L
risk        # Display risk management limits
quit        # Shutdown engine gracefully
```

## Architecture

### Core Components

**TradingEngine**
- Coordinates all system components
- Manages multi-threaded execution
- Routes orders to appropriate order books
- Handles trade settlement

**OrderBook**
- Thread-safe order matching with price-time priority
- Separate buy (bid) and sell (ask) heaps
- Maintains trade history and last trade price
- Calculates bid-ask spread and market depth

**Portfolio**
- Real-time position tracking with average cost basis
- Unrealized P&L calculation based on current market prices
- Realized P&L from closed trades
- Thread-safe balance and position updates

**RiskManager**
- Pre-trade risk validation
- Position concentration limits
- Rate limiting per client
- Daily loss circuit breakers

**MarketDataFeed**
- Simulated continuous price updates
- Thread-safe price distribution
- Configurable volatility parameters

### Threading Model

1. **Main Thread**: Order submission and interactive commands
2. **Market Data Thread**: Updates prices every 3 seconds
3. **Monitor Thread**: Displays real-time status every 5 seconds

All threads use mutex protection for safe concurrent access to shared resources.

## Risk Controls

### Position Management
- Maximum $50,000 position value per symbol
- Prevents over-concentration in single instruments

### Loss Protection
- $10,000 daily loss limit across all positions
- Automatic order rejection when limit breached

### Order Controls
- Maximum $25,000 per order
- Maximum 1,000 shares per order
- Minimum $5,000 account balance required

### Rate Limiting
- 20 orders per minute per client
- Prevents excessive order flow

## Default Configuration

### Client Accounts
- RetailTrader1: $100,000
- RetailTrader2: $150,000
- HFT_Firm: $500,000
- InstitutionalClient: $1,000,000

### Symbols
- AAPL: ~$150
- GOOGL: ~$2,500
- MSFT: ~$300
- TSLA: ~$800
- AMZN: ~$3,200

Prices update continuously with ±1.5% volatility.

## Technical Details

**Language**: C++17  
**Threading**: std::thread with mutex synchronization  
**Data Structures**: Priority queues (heaps) for order books  
**Performance**: O(log n) order insertion, O(1) best bid/ask retrieval

## Example Output
```
[ORDER 1] BUY 100 AAPL @ $149.50 | Client: RetailTrader1 | Status: PENDING
[TRADE 1] AAPL | 25 @ $150.50 | Buyer: HFT_Firm | Seller: RetailTrader2

╔═══════════════════════════════════════════════════════════╗
║         REAL-TIME MARKET & PORTFOLIO MONITOR             ║
╚═══════════════════════════════════════════════════════════╝

--- Real-Time P&L Tracking ---
  RetailTrader1: Realized $0.00 | Unrealized $-50.00 | Total $-50.00
  HFT_Firm: Realized $-25.00 | Unrealized $12.50 | Total $-12.50
```

## License
Educational use - free to modify and extend.