# Simple Trading Engine

A lightweight C++ trading engine simulator with order matching, portfolio management, and risk controls.

## Features

- **Order Book Matching**: Price-time priority matching for limit and market orders
- **Multiple Order Types**: Market, Limit, Stop, and Stop-Limit orders
- **Portfolio Management**: Track positions, cash balance, and P&L
- **Risk Management**: Position size limits, daily loss limits, and buying power checks
- **Real-time Simulation**: Simulated market data feed with price updates

## Building

```bash
g++ -std=c++17 -o trading_engine trading_engine.cpp
./trading_engine
```

## Quick Start

The engine runs an automatic simulation on startup with sample trades, then enters interactive mode.

### Example Orders

```cpp
// Submit a limit buy order
engine.submit_order("AAPL", OrderSide::BUY, OrderType::LIMIT, 149.50, 100, "Trader1");

// Submit a market sell order
engine.submit_order("AAPL", OrderSide::SELL, OrderType::MARKET, 0, 50, "Trader2");
```

### Interactive Commands

- `status` - View market prices and order book
- `portfolio` - View all client portfolios
- `quit` - Exit the program

## Components

- **OrderBook**: Manages buy/sell orders with price-time priority
- **Portfolio**: Tracks positions, cash, and calculates P&L
- **RiskManager**: Enforces trading limits and risk controls
- **TradingEngine**: Coordinates order flow and trade execution

## Order Matching Logic

1. Market orders match immediately at best available price
2. Limit orders match when price conditions are met
3. Unmatched limit orders remain in the book
4. Price-time priority: better prices execute first, then earliest timestamps

## Default Configuration

- Initial cash: $100,000 per client
- Max position size: $10,000
- Max daily loss: $5,000
- Sample symbols: AAPL, GOOGL, MSFT, TSLA

## License

Free to use and modify for educational purposes.