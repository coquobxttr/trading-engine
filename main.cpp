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
enum class OrderStatus { PENDING, PARTIAL_FILL, FILLED, CANCELLED };
enum class TimeInForce { DAY, IOC, FOK, GTC }; // Immediate or Cancel, Fill or Kill, Good Till Cancel

// Order class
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
    
    Order(const std::string& sym, OrderSide s, OrderType t, double p, uint32_t q, 
          const std::string& client, TimeInForce time_in_force = TimeInForce::DAY)
        : order_id(++next_order_id), symbol(sym), side(s), type(t), price(p), 
          quantity(q), filled_quantity(0), status(OrderStatus::PENDING), 
          tif(time_in_force), timestamp(std::chrono::system_clock::now()), client_id(client) {}
    
    uint32_t remaining_quantity() const { return quantity - filled_quantity; }
    bool is_complete() const { return filled_quantity == quantity; }
    double get_effective_price(double market_price) const {
        if (type == OrderType::MARKET) return market_price;
        return price;
    }
};

uint64_t Order::next_order_id = 0;

// Trade execution result
class Trade {
public:
    static uint64_t next_trade_id;
    
    uint64_t trade_id;
    std::string symbol;
    uint64_t buy_order_id;
    uint64_t sell_order_id;
    double price;
    uint32_t quantity;
    std::chrono::system_clock::time_point timestamp;
    
    Trade(const std::string& sym, uint64_t buy_id, uint64_t sell_id, double p, uint32_t q)
        : trade_id(++next_trade_id), symbol(sym), buy_order_id(buy_id), 
          sell_order_id(sell_id), price(p), quantity(q), 
          timestamp(std::chrono::system_clock::now()) {}
};

uint64_t Trade::next_trade_id = 0;

// Comparator for buy orders (bids) - max heap by price, then time priority
struct BuyOrderComparator {
    bool operator()(const std::shared_ptr<Order>& a, const std::shared_ptr<Order>& b) const {
        if (a->price != b->price) return a->price < b->price; // Higher price first
        return a->timestamp > b->timestamp; // Earlier time first
    }
};

// Comparator for sell orders (asks) - min heap by price, then time priority
struct SellOrderComparator {
    bool operator()(const std::shared_ptr<Order>& a, const std::shared_ptr<Order>& b) const {
        if (a->price != b->price) return a->price > b->price; // Lower price first
        return a->timestamp > b->timestamp; // Earlier time first
    }
};

// Order Book for price-time priority matching
class OrderBook {
private:
    std::string symbol;
    
    // Buy orders (bids) - max heap by price
    std::priority_queue<std::shared_ptr<Order>, std::vector<std::shared_ptr<Order>>, BuyOrderComparator> buy_orders;
    
    // Sell orders (asks) - min heap by price
    std::priority_queue<std::shared_ptr<Order>, std::vector<std::shared_ptr<Order>>, SellOrderComparator> sell_orders;
    
    std::vector<Trade> trade_history;
    double last_trade_price = 0.0;
    
public:
    OrderBook(const std::string& sym) : symbol(sym) {}
    
    std::vector<Trade> add_order(std::shared_ptr<Order> order) {
        std::vector<Trade> trades;
        
        if (order->side == OrderSide::BUY) {
            trades = match_buy_order(order);
            if (!order->is_complete() && order->type != OrderType::MARKET) {
                buy_orders.push(order);
            }
        } else {
            trades = match_sell_order(order);
            if (!order->is_complete() && order->type != OrderType::MARKET) {
                sell_orders.push(order);
            }
        }
        
        // Update trade history
        for (const auto& trade : trades) {
            trade_history.push_back(trade);
            last_trade_price = trade.price;
        }
        
        return trades;
    }
    
    std::vector<Trade> match_buy_order(std::shared_ptr<Order> buy_order) {
        std::vector<Trade> trades;
        std::vector<std::shared_ptr<Order>> remaining_sells;
        
        while (!sell_orders.empty() && !buy_order->is_complete()) {
            auto sell_order = sell_orders.top();
            sell_orders.pop();
            
            if (sell_order->status == OrderStatus::CANCELLED) continue;
            
            bool can_match = false;
            double trade_price = sell_order->price;
            
            if (buy_order->type == OrderType::MARKET) {
                can_match = true;
            } else if (buy_order->price >= sell_order->price) {
                can_match = true;
            }
            
            if (can_match) {
                uint32_t trade_quantity = std::min(buy_order->remaining_quantity(), 
                                                 sell_order->remaining_quantity());
                
                // Execute trade
                trades.emplace_back(symbol, buy_order->order_id, sell_order->order_id, 
                                  trade_price, trade_quantity);
                
                buy_order->filled_quantity += trade_quantity;
                sell_order->filled_quantity += trade_quantity;
                
                if (buy_order->is_complete()) buy_order->status = OrderStatus::FILLED;
                else buy_order->status = OrderStatus::PARTIAL_FILL;
                
                if (sell_order->is_complete()) sell_order->status = OrderStatus::FILLED;
                else sell_order->status = OrderStatus::PARTIAL_FILL;
                
                // Keep partially filled sell order
                if (!sell_order->is_complete()) {
                    remaining_sells.push_back(sell_order);
                }
            } else {
                remaining_sells.push_back(sell_order);
            }
        }
        
        // Put back unmatched orders
        for (auto& order : remaining_sells) {
            sell_orders.push(order);
        }
        
        return trades;
    }
    
    std::vector<Trade> match_sell_order(std::shared_ptr<Order> sell_order) {
        std::vector<Trade> trades;
        std::vector<std::shared_ptr<Order>> remaining_buys;
        
        while (!buy_orders.empty() && !sell_order->is_complete()) {
            auto buy_order = buy_orders.top();
            buy_orders.pop();
            
            if (buy_order->status == OrderStatus::CANCELLED) continue;
            
            bool can_match = false;
            double trade_price = buy_order->price;
            
            if (sell_order->type == OrderType::MARKET) {
                can_match = true;
            } else if (buy_order->price >= sell_order->price) {
                can_match = true;
            }
            
            if (can_match) {
                uint32_t trade_quantity = std::min(buy_order->remaining_quantity(), 
                                                 sell_order->remaining_quantity());
                
                // Execute trade
                trades.emplace_back(symbol, buy_order->order_id, sell_order->order_id, 
                                  trade_price, trade_quantity);
                
                buy_order->filled_quantity += trade_quantity;
                sell_order->filled_quantity += trade_quantity;
                
                if (buy_order->is_complete()) buy_order->status = OrderStatus::FILLED;
                else buy_order->status = OrderStatus::PARTIAL_FILL;
                
                if (sell_order->is_complete()) sell_order->status = OrderStatus::FILLED;
                else sell_order->status = OrderStatus::PARTIAL_FILL;
                
                // Keep partially filled buy order
                if (!buy_order->is_complete()) {
                    remaining_buys.push_back(buy_order);
                }
            } else {
                remaining_buys.push_back(buy_order);
            }
        }
        
        // Put back unmatched orders
        for (auto& order : remaining_buys) {
            buy_orders.push(order);
        }
        
        return trades;
    }
    
    double get_best_bid() const {
        return buy_orders.empty() ? 0.0 : buy_orders.top()->price;
    }
    
    double get_best_ask() const {
        return sell_orders.empty() ? 0.0 : sell_orders.top()->price;
    }
    
    double get_last_price() const { return last_trade_price; }
    
    size_t get_bid_depth() const { return buy_orders.size(); }
    size_t get_ask_depth() const { return sell_orders.size(); }
    
    void print_book_status() const {
        std::cout << "=== Order Book for " << symbol << " ===" << std::endl;
        std::cout << "Best Bid: $" << get_best_bid() << " (" << get_bid_depth() << " orders)" << std::endl;
        std::cout << "Best Ask: $" << get_best_ask() << " (" << get_ask_depth() << " orders)" << std::endl;
        std::cout << "Last Trade: $" << get_last_price() << std::endl;
        std::cout << "Spread: $" << (get_best_ask() - get_best_bid()) << std::endl;
    }
};

// Portfolio management
class Portfolio {
private:
    std::string client_id;
    double cash_balance;
    std::map<std::string, uint32_t> positions; // symbol -> quantity
    std::map<std::string, double> avg_prices;  // symbol -> average price
    double total_pnl;
    
public:
    Portfolio(const std::string& client, double initial_cash) 
        : client_id(client), cash_balance(initial_cash), total_pnl(0.0) {}
    
    bool can_buy(const std::string& symbol, uint32_t quantity, double price) const {
        return cash_balance >= (quantity * price);
    }
    
    bool can_sell(const std::string& symbol, uint32_t quantity) const {
        auto it = positions.find(symbol);
        return it != positions.end() && it->second >= quantity;
    }
    
    void execute_buy(const std::string& symbol, uint32_t quantity, double price) {
        double cost = quantity * price;
        cash_balance -= cost;
        
        auto current_pos = positions[symbol];
        auto current_avg = avg_prices[symbol];
        
        // Update average price
        if (current_pos > 0) {
            avg_prices[symbol] = ((current_pos * current_avg) + (quantity * price)) / (current_pos + quantity);
        } else {
            avg_prices[symbol] = price;
        }
        
        positions[symbol] += quantity;
    }
    
    void execute_sell(const std::string& symbol, uint32_t quantity, double price) {
        double proceeds = quantity * price;
        cash_balance += proceeds;
        
        // Calculate P&L
        auto avg_price = avg_prices[symbol];
        double trade_pnl = quantity * (price - avg_price);
        total_pnl += trade_pnl;
        
        positions[symbol] -= quantity;
        if (positions[symbol] == 0) {
            positions.erase(symbol);
            avg_prices.erase(symbol);
        }
    }
    
    double get_cash() const { return cash_balance; }
    double get_total_pnl() const { return total_pnl; }
    
    double calculate_portfolio_value(const std::map<std::string, double>& market_prices) const {
        double total_value = cash_balance;
        for (const auto& pos : positions) {
            auto it = market_prices.find(pos.first);
            if (it != market_prices.end()) {
                total_value += pos.second * it->second;
            }
        }
        return total_value;
    }
    
    void print_portfolio() const {
        std::cout << "\n=== Portfolio for " << client_id << " ===" << std::endl;
        std::cout << "Cash: $" << std::fixed << std::setprecision(2) << cash_balance << std::endl;
        std::cout << "Total P&L: $" << total_pnl << std::endl;
        std::cout << "Positions:" << std::endl;
        for (const auto& pos : positions) {
            std::cout << "  " << pos.first << ": " << pos.second 
                     << " shares @ $" << avg_prices.at(pos.first) << " avg" << std::endl;
        }
    }
};

// Risk Management System
class RiskManager {
private:
    double max_position_size;
    double max_daily_loss;
    std::map<std::string, double> daily_pnl;
    
public:
    RiskManager(double max_pos = 10000, double max_loss = 5000) 
        : max_position_size(max_pos), max_daily_loss(max_loss) {}
    
    bool check_order_risk(const Order& order, const Portfolio& portfolio) {
        // Check position size limit
        double order_value = order.quantity * order.price;
        if (order_value > max_position_size) {
            std::cout << "Risk Check FAILED: Order size exceeds limit" << std::endl;
            return false;
        }
        
        // Check daily loss limit
        if (portfolio.get_total_pnl() < -max_daily_loss) {
            std::cout << "Risk Check FAILED: Daily loss limit exceeded" << std::endl;
            return false;
        }
        
        // Check buying power for buy orders
        if (order.side == OrderSide::BUY && !portfolio.can_buy(order.symbol, order.quantity, order.price)) {
            std::cout << "Risk Check FAILED: Insufficient buying power" << std::endl;
            return false;
        }
        
        // Check position availability for sell orders
        if (order.side == OrderSide::SELL && !portfolio.can_sell(order.symbol, order.quantity)) {
            std::cout << "Risk Check FAILED: Insufficient position to sell" << std::endl;
            return false;
        }
        
        return true;
    }
};

// Market Data Feed (simulated)
class MarketDataFeed {
private:
    std::map<std::string, double> current_prices;
    std::random_device rd;
    std::mt19937 gen;
    std::uniform_real_distribution<> price_change_dist;
    
public:
    MarketDataFeed() : gen(rd()), price_change_dist(-0.02, 0.02) {
        // Initialize some sample prices
        current_prices["AAPL"] = 150.00;
        current_prices["GOOGL"] = 2500.00;
        current_prices["MSFT"] = 300.00;
        current_prices["TSLA"] = 800.00;
    }
    
    void update_prices() {
        for (auto& [symbol, price] : current_prices) {
            double change_pct = price_change_dist(gen);
            price *= (1.0 + change_pct);
            price = std::max(price, 1.0); // Prevent negative prices
        }
    }
    
    double get_price(const std::string& symbol) const {
        auto it = current_prices.find(symbol);
        return it != current_prices.end() ? it->second : 0.0;
    }
    
    const std::map<std::string, double>& get_all_prices() const {
        return current_prices;
    }
};

// Main Trading Engine
class TradingEngine {
private:
    std::map<std::string, std::unique_ptr<OrderBook>> order_books;
    std::map<std::string, std::unique_ptr<Portfolio>> portfolios;
    std::unique_ptr<RiskManager> risk_manager;
    std::unique_ptr<MarketDataFeed> market_data;
    std::map<uint64_t, std::shared_ptr<Order>> active_orders;
    
public:
    TradingEngine() {
        risk_manager = std::make_unique<RiskManager>();
        market_data = std::make_unique<MarketDataFeed>();
    }
    
    void add_symbol(const std::string& symbol) {
        order_books[symbol] = std::make_unique<OrderBook>(symbol);
    }
    
    void add_client(const std::string& client_id, double initial_cash = 100000.0) {
        portfolios[client_id] = std::make_unique<Portfolio>(client_id, initial_cash);
    }
    
    uint64_t submit_order(const std::string& symbol, OrderSide side, OrderType type,
                         double price, uint32_t quantity, const std::string& client_id) {
        
        // Create order
        auto order = std::make_shared<Order>(symbol, side, type, price, quantity, client_id);
        
        // Check if portfolio exists
        if (portfolios.find(client_id) == portfolios.end()) {
            std::cout << "Error: Client " << client_id << " not found!" << std::endl;
            return 0;
        }
        
        auto& portfolio = *portfolios[client_id];
        
        // Risk management check
        if (!risk_manager->check_order_risk(*order, portfolio)) {
            order->status = OrderStatus::CANCELLED;
            return order->order_id;
        }
        
        // Ensure order book exists
        if (order_books.find(symbol) == order_books.end()) {
            add_symbol(symbol);
        }
        
        // Store active order
        active_orders[order->order_id] = order;
        
        // Submit to order book and get trades
        auto trades = order_books[symbol]->add_order(order);
        
        // Process trades and update portfolios
        for (const auto& trade : trades) {
            process_trade(trade);
        }
        
        std::cout << "Order " << order->order_id << " submitted: " 
                  << (side == OrderSide::BUY ? "BUY" : "SELL") << " "
                  << quantity << " " << symbol << " @ $" << price 
                  << " [Status: " << static_cast<int>(order->status) << "]" << std::endl;
        
        return order->order_id;
    }
    
    void process_trade(const Trade& trade) {
        // Find the orders involved
        auto buy_order = active_orders[trade.buy_order_id];
        auto sell_order = active_orders[trade.sell_order_id];
        
        if (!buy_order || !sell_order) return;
        
        // Update portfolios
        auto& buy_portfolio = *portfolios[buy_order->client_id];
        auto& sell_portfolio = *portfolios[sell_order->client_id];
        
        buy_portfolio.execute_buy(trade.symbol, trade.quantity, trade.price);
        sell_portfolio.execute_sell(trade.symbol, trade.quantity, trade.price);
        
        std::cout << "TRADE EXECUTED: " << trade.trade_id 
                  << " | " << trade.symbol 
                  << " | " << trade.quantity << " @ $" << trade.price << std::endl;
    }
    
    void cancel_order(uint64_t order_id) {
        auto it = active_orders.find(order_id);
        if (it != active_orders.end()) {
            it->second->status = OrderStatus::CANCELLED;
            std::cout << "Order " << order_id << " cancelled" << std::endl;
        }
    }
    
    void print_market_status() {
        market_data->update_prices();
        std::cout << "\n=== MARKET STATUS ===" << std::endl;
        for (const auto& [symbol, price] : market_data->get_all_prices()) {
            std::cout << symbol << ": $" << std::fixed << std::setprecision(2) << price << std::endl;
        }
        
        for (const auto& [symbol, book] : order_books) {
            book->print_book_status();
            std::cout << std::endl;
        }
    }
    
    void print_all_portfolios() {
        for (const auto& [client_id, portfolio] : portfolios) {
            portfolio->print_portfolio();
        }
    }
    
    void run_simulation() {
        std::cout << "=== TRADING ENGINE SIMULATION ===" << std::endl;
        
        // Add symbols and clients
        add_symbol("AAPL");
        add_symbol("GOOGL");
        add_client("Trader1", 100000);
        add_client("Trader2", 150000);
        add_client("HFT_Firm", 500000);
        
        // Submit various orders
        submit_order("AAPL", OrderSide::BUY, OrderType::LIMIT, 149.50, 100, "Trader1");
        submit_order("AAPL", OrderSide::SELL, OrderType::LIMIT, 150.50, 50, "Trader2");
        submit_order("AAPL", OrderSide::BUY, OrderType::MARKET, 0, 25, "HFT_Firm");
        
        submit_order("GOOGL", OrderSide::BUY, OrderType::LIMIT, 2495.00, 10, "Trader1");
        submit_order("GOOGL", OrderSide::SELL, OrderType::LIMIT, 2505.00, 15, "Trader2");
        
        // Market order that should match
        submit_order("AAPL", OrderSide::SELL, OrderType::MARKET, 0, 75, "HFT_Firm");
        
        print_market_status();
        print_all_portfolios();
    }
};

// Demo/Test function
int main() {
    try {
        TradingEngine engine;
        engine.run_simulation();
        
        std::cout << "\n=== Interactive Mode (Enter commands) ===" << std::endl;
        std::cout << "Commands: buy/sell [symbol] [quantity] [price] [client]" << std::endl;
        std::cout << "          status, portfolio, quit" << std::endl;
        
        std::string command;
        while (std::cout << "\n> " && std::getline(std::cin, command) && command != "quit") {
            if (command == "status") {
                engine.print_market_status();
            } else if (command == "portfolio") {
                engine.print_all_portfolios();
            } else {
                // Simple command parsing for demo
                std::cout << "Command processed: " << command << std::endl;
            }
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}