#ifndef TRADING_ENGINE_H
#define TRADING_ENGINE_H

#include <iostream>
#include <map>
#include <queue>
#include <vector>
#include <string>
#include <chrono>
#include <memory>
#include <algorithm>
#include <iomanip>
#include <random>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <sstream>

// Forward declarations
class Order;
class Trade;
class OrderBook;
class Portfolio;
class RiskManager;
class MarketDataFeed;

// Enums for order and trade types
enum class OrderType { MARKET, LIMIT, STOP, STOP_LIMIT };
enum class OrderSide { BUY, SELL };
enum class OrderStatus { PENDING, PARTIAL_FILL, FILLED, CANCELLED, REJECTED };
enum class TimeInForce { DAY, IOC, FOK, GTC };

// Order class DECLARATION
class Order {
public:
    static uint64_t next_order_id;
    
    uint64_t order_id;
    std::string symbol;
    OrderSide side;
    OrderType type;
    double price;
    uint32_t quantity;
    uint32_t filled_quantity;
    OrderStatus status;
    TimeInForce tif;
    std::chrono::system_clock::time_point timestamp;
    std::string client_id;
    
    // Constructor declaration
    Order(const std::string& sym, OrderSide s, OrderType t, double p, uint32_t q, 
          const std::string& client, TimeInForce time_in_force = TimeInForce::DAY);
    
    // Method declarations
    uint32_t remaining_quantity() const;
    bool is_complete() const;
    double get_effective_price(double market_price) const;
};

// Trade execution result DECLARATION
class Trade {
public:
    static uint64_t next_trade_id;
    
    uint64_t trade_id;
    std::string symbol;
    uint64_t buy_order_id;
    uint64_t sell_order_id;
    std::string buy_client_id;
    std::string sell_client_id;
    double price;
    uint32_t quantity;
    std::chrono::system_clock::time_point timestamp;
    
    // Constructor declaration
    Trade(const std::string& sym, uint64_t buy_id, uint64_t sell_id, 
          const std::string& buy_client, const std::string& sell_client,
          double p, uint32_t q);
};

// Comparator for buy orders (bids) - max heap by price, then time priority
struct BuyOrderComparator {
    bool operator()(const std::shared_ptr<Order>& a, const std::shared_ptr<Order>& b) const;
};

// Comparator for sell orders (asks) - min heap by price, then time priority
struct SellOrderComparator {
    bool operator()(const std::shared_ptr<Order>& a, const std::shared_ptr<Order>& b) const;
};

// Order Book for price-time priority matching DECLARATION
class OrderBook {
private:
    std::string symbol;
    mutable std::mutex book_mutex;
    
    std::priority_queue<std::shared_ptr<Order>, std::vector<std::shared_ptr<Order>>, BuyOrderComparator> buy_orders;
    std::priority_queue<std::shared_ptr<Order>, std::vector<std::shared_ptr<Order>>, SellOrderComparator> sell_orders;
    
    std::vector<Trade> trade_history;
    double last_trade_price;
    
public:
    // Constructor declaration
    OrderBook(const std::string& sym);
    
    // Method declarations
    std::vector<Trade> add_order(std::shared_ptr<Order> order);
    std::vector<Trade> match_buy_order(std::shared_ptr<Order> buy_order);
    std::vector<Trade> match_sell_order(std::shared_ptr<Order> sell_order);
    double get_best_bid() const;
    double get_best_ask() const;
    double get_last_price() const;
    size_t get_bid_depth() const;
    size_t get_ask_depth() const;
    void print_book_status() const;
};

// Portfolio management with real-time P&L tracking DECLARATION
class Portfolio {
private:
    std::string client_id;
    double cash_balance;
    double initial_balance;
    std::map<std::string, uint32_t> positions;
    std::map<std::string, double> avg_prices;
    double realized_pnl;
    mutable std::mutex portfolio_mutex;
    
public:
    // Constructor declaration
    Portfolio(const std::string& client, double initial_cash);
    
    // Method declarations
    bool can_buy(const std::string& symbol, uint32_t quantity, double price) const;
    bool can_sell(const std::string& symbol, uint32_t quantity) const;
    void execute_buy(const std::string& symbol, uint32_t quantity, double price);
    void execute_sell(const std::string& symbol, uint32_t quantity, double price);
    double get_cash() const;
    double get_realized_pnl() const;
    double get_unrealized_pnl(const std::map<std::string, double>& market_prices) const;
    double get_total_pnl(const std::map<std::string, double>& market_prices) const;
    double calculate_portfolio_value(const std::map<std::string, double>& market_prices) const;
    uint32_t get_position(const std::string& symbol) const;
    void print_portfolio(const std::map<std::string, double>& market_prices) const;
    std::string get_client_id() const;
};

// Enhanced Risk Management Framework DECLARATION
class RiskManager {
private:
    struct RiskLimits {
        double max_position_value;
        double max_daily_loss;
        double max_order_value;
        uint32_t max_order_quantity;
        double min_account_balance;
        uint32_t max_orders_per_minute;
    };
    
    RiskLimits limits;
    std::map<std::string, std::vector<std::chrono::system_clock::time_point>> order_times;
    mutable std::mutex risk_mutex;
    
public:
    // Constructor declaration
    RiskManager();
    
    // Method declarations
    bool check_order_risk(const Order& order, const Portfolio& portfolio, 
                         const std::map<std::string, double>& market_prices);
    bool check_order_rate_limit(const std::string& client_id);
    void print_risk_status() const;
};

// Simulated Market Data Feed with continuous updates DECLARATION
class MarketDataFeed {
private:
    std::map<std::string, double> current_prices;
    std::random_device rd;
    std::mt19937 gen;
    std::uniform_real_distribution<> price_change_dist;
    mutable std::mutex price_mutex;
    std::atomic<uint64_t> update_count;
    
public:
    // Constructor declaration
    MarketDataFeed();
    
    // Method declarations
    void update_prices();
    double get_price(const std::string& symbol) const;
    std::map<std::string, double> get_all_prices() const;
    uint64_t get_update_count() const;
};

// Multi-threaded Trading Engine with real-time monitoring DECLARATION
class TradingEngine {
private:
    std::map<std::string, std::unique_ptr<OrderBook>> order_books;
    std::map<std::string, std::unique_ptr<Portfolio>> portfolios;
    std::unique_ptr<RiskManager> risk_manager;
    std::unique_ptr<MarketDataFeed> market_data;
    std::map<uint64_t, std::shared_ptr<Order>> active_orders;
    
    std::atomic<bool> running;
    std::thread market_thread;
    std::thread monitor_thread;
    std::mutex engine_mutex;
    
public:
    // Constructor and destructor declarations
    TradingEngine();
    ~TradingEngine();
    
    // Method declarations
    void start();
    void stop();
    void add_symbol(const std::string& symbol);
    void add_client(const std::string& client_id, double initial_cash = 100000.0);
    uint64_t submit_order(const std::string& symbol, OrderSide side, OrderType type,
                         double price, uint32_t quantity, const std::string& client_id);
    void process_trade(const Trade& trade);
    void print_realtime_status();
    void print_market_status();
    void print_all_portfolios();
    void print_risk_limits();
    std::string status_to_string(OrderStatus status);
    void run_simulation();
};

#endif // TRADING_ENGINE_H