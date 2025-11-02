#include "trading_engine.h"

// Initialize static members
uint64_t Order::next_order_id = 0;
uint64_t Trade::next_trade_id = 0;

// Order class IMPLEMENTATION
Order::Order(const std::string& sym, OrderSide s, OrderType t, double p, uint32_t q, 
      const std::string& client, TimeInForce time_in_force)
    : order_id(++next_order_id), symbol(sym), side(s), type(t), price(p), 
      quantity(q), filled_quantity(0), status(OrderStatus::PENDING), 
      tif(time_in_force), timestamp(std::chrono::system_clock::now()), client_id(client) {}

uint32_t Order::remaining_quantity() const { 
    return quantity - filled_quantity; 
}

bool Order::is_complete() const { 
    return filled_quantity == quantity; 
}

double Order::get_effective_price(double market_price) const {
    if (type == OrderType::MARKET) return market_price;
    return price;
}

// Trade class IMPLEMENTATION
Trade::Trade(const std::string& sym, uint64_t buy_id, uint64_t sell_id, 
      const std::string& buy_client, const std::string& sell_client,
      double p, uint32_t q)
    : trade_id(++next_trade_id), symbol(sym), buy_order_id(buy_id), 
      sell_order_id(sell_id), buy_client_id(buy_client), sell_client_id(sell_client),
      price(p), quantity(q), timestamp(std::chrono::system_clock::now()) {}

// Comparators IMPLEMENTATION
bool BuyOrderComparator::operator()(const std::shared_ptr<Order>& a, const std::shared_ptr<Order>& b) const {
    if (a->price != b->price) return a->price < b->price;
    return a->timestamp > b->timestamp;
}

bool SellOrderComparator::operator()(const std::shared_ptr<Order>& a, const std::shared_ptr<Order>& b) const {
    if (a->price != b->price) return a->price > b->price;
    return a->timestamp > b->timestamp;
}

// OrderBook class IMPLEMENTATION
OrderBook::OrderBook(const std::string& sym) : symbol(sym), last_trade_price(0.0) {}

std::vector<Trade> OrderBook::add_order(std::shared_ptr<Order> order) {
    std::lock_guard<std::mutex> lock(book_mutex);
    std::vector<Trade> trades;
    
    if (order->side == OrderSide::BUY) {
        trades = match_buy_order(order);
        if (!order->is_complete() && order->type != OrderType::MARKET && order->status != OrderStatus::CANCELLED) {
            buy_orders.push(order);
        }
    } else {
        trades = match_sell_order(order);
        if (!order->is_complete() && order->type != OrderType::MARKET && order->status != OrderStatus::CANCELLED) {
            sell_orders.push(order);
        }
    }
    
    for (const auto& trade : trades) {
        trade_history.push_back(trade);
        last_trade_price = trade.price;
    }
    
    return trades;
}

std::vector<Trade> OrderBook::match_buy_order(std::shared_ptr<Order> buy_order) {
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
            
            trades.emplace_back(symbol, buy_order->order_id, sell_order->order_id,
                              buy_order->client_id, sell_order->client_id,
                              trade_price, trade_quantity);
            
            buy_order->filled_quantity += trade_quantity;
            sell_order->filled_quantity += trade_quantity;
            
            if (buy_order->is_complete()) buy_order->status = OrderStatus::FILLED;
            else buy_order->status = OrderStatus::PARTIAL_FILL;
            
            if (sell_order->is_complete()) sell_order->status = OrderStatus::FILLED;
            else sell_order->status = OrderStatus::PARTIAL_FILL;
            
            if (!sell_order->is_complete()) {
                remaining_sells.push_back(sell_order);
            }
        } else {
            remaining_sells.push_back(sell_order);
        }
    }
    
    for (auto& order : remaining_sells) {
        sell_orders.push(order);
    }
    
    return trades;
}

std::vector<Trade> OrderBook::match_sell_order(std::shared_ptr<Order> sell_order) {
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
            
            trades.emplace_back(symbol, buy_order->order_id, sell_order->order_id,
                              buy_order->client_id, sell_order->client_id,
                              trade_price, trade_quantity);
            
            buy_order->filled_quantity += trade_quantity;
            sell_order->filled_quantity += trade_quantity;
            
            if (buy_order->is_complete()) buy_order->status = OrderStatus::FILLED;
            else buy_order->status = OrderStatus::PARTIAL_FILL;
            
            if (sell_order->is_complete()) sell_order->status = OrderStatus::FILLED;
            else sell_order->status = OrderStatus::PARTIAL_FILL;
            
            if (!buy_order->is_complete()) {
                remaining_buys.push_back(buy_order);
            }
        } else {
            remaining_buys.push_back(buy_order);
        }
    }
    
    for (auto& order : remaining_buys) {
        buy_orders.push(order);
    }
    
    return trades;
}

double OrderBook::get_best_bid() const {
    std::lock_guard<std::mutex> lock(book_mutex);
    return buy_orders.empty() ? 0.0 : buy_orders.top()->price;
}

double OrderBook::get_best_ask() const {
    std::lock_guard<std::mutex> lock(book_mutex);
    return sell_orders.empty() ? 0.0 : sell_orders.top()->price;
}

double OrderBook::get_last_price() const { 
    std::lock_guard<std::mutex> lock(book_mutex);
    return last_trade_price; 
}

size_t OrderBook::get_bid_depth() const { 
    std::lock_guard<std::mutex> lock(book_mutex);
    return buy_orders.size(); 
}

size_t OrderBook::get_ask_depth() const { 
    std::lock_guard<std::mutex> lock(book_mutex);
    return sell_orders.size(); 
}

void OrderBook::print_book_status() const {
    std::lock_guard<std::mutex> lock(book_mutex);
    std::cout << "  " << symbol << " - Bid: $" << get_best_bid() 
              << " (" << get_bid_depth() << ") | Ask: $" << get_best_ask() 
              << " (" << get_ask_depth() << ") | Last: $" << last_trade_price 
              << " | Spread: $" << (get_best_ask() - get_best_bid()) << std::endl;
}

// Portfolio class IMPLEMENTATION
Portfolio::Portfolio(const std::string& client, double initial_cash) 
    : client_id(client), cash_balance(initial_cash), initial_balance(initial_cash), realized_pnl(0.0) {}

bool Portfolio::can_buy(const std::string& symbol, uint32_t quantity, double price) const {
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    return cash_balance >= (quantity * price);
}

bool Portfolio::can_sell(const std::string& symbol, uint32_t quantity) const {
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    auto it = positions.find(symbol);
    return it != positions.end() && it->second >= quantity;
}

void Portfolio::execute_buy(const std::string& symbol, uint32_t quantity, double price) {
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    double cost = quantity * price;
    cash_balance -= cost;
    
    auto current_pos = positions[symbol];
    auto current_avg = avg_prices[symbol];
    
    if (current_pos > 0) {
        avg_prices[symbol] = ((current_pos * current_avg) + (quantity * price)) / (current_pos + quantity);
    } else {
        avg_prices[symbol] = price;
    }
    
    positions[symbol] += quantity;
}

void Portfolio::execute_sell(const std::string& symbol, uint32_t quantity, double price) {
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    double proceeds = quantity * price;
    cash_balance += proceeds;
    
    auto avg_price = avg_prices[symbol];
    double trade_pnl = quantity * (price - avg_price);
    realized_pnl += trade_pnl;
    
    positions[symbol] -= quantity;
    if (positions[symbol] == 0) {
        positions.erase(symbol);
        avg_prices.erase(symbol);
    }
}

double Portfolio::get_cash() const { 
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    return cash_balance; 
}

double Portfolio::get_realized_pnl() const { 
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    return realized_pnl; 
}

double Portfolio::get_unrealized_pnl(const std::map<std::string, double>& market_prices) const {
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    double unrealized = 0.0;
    for (const auto& [symbol, quantity] : positions) {
        auto it = market_prices.find(symbol);
        if (it != market_prices.end()) {
            double current_price = it->second;
            double avg_price = avg_prices.at(symbol);
            unrealized += quantity * (current_price - avg_price);
        }
    }
    return unrealized;
}

double Portfolio::get_total_pnl(const std::map<std::string, double>& market_prices) const {
    return get_realized_pnl() + get_unrealized_pnl(market_prices);
}

double Portfolio::calculate_portfolio_value(const std::map<std::string, double>& market_prices) const {
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    double total_value = cash_balance;
    for (const auto& [symbol, quantity] : positions) {
        auto it = market_prices.find(symbol);
        if (it != market_prices.end()) {
            total_value += quantity * it->second;
        }
    }
    return total_value;
}

uint32_t Portfolio::get_position(const std::string& symbol) const {
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    auto it = positions.find(symbol);
    return it != positions.end() ? it->second : 0;
}

void Portfolio::print_portfolio(const std::map<std::string, double>& market_prices) const {
    std::lock_guard<std::mutex> lock(portfolio_mutex);
    double unrealized = get_unrealized_pnl(market_prices);
    double total = realized_pnl + unrealized;
    double portfolio_value = calculate_portfolio_value(market_prices);
    double return_pct = ((portfolio_value - initial_balance) / initial_balance) * 100.0;
    
    std::cout << "\n=== Portfolio: " << client_id << " ===" << std::endl;
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "Cash: $" << cash_balance << " | Portfolio Value: $" << portfolio_value << std::endl;
    std::cout << "Realized P&L: $" << realized_pnl << " | Unrealized P&L: $" << unrealized 
              << " | Total P&L: $" << total << " (" << return_pct << "%)" << std::endl;
    
    if (!positions.empty()) {
        std::cout << "Positions:" << std::endl;
        for (const auto& [symbol, quantity] : positions) {
            auto it = market_prices.find(symbol);
            double market_price = it != market_prices.end() ? it->second : 0.0;
            double avg_price = avg_prices.at(symbol);
            double position_pnl = quantity * (market_price - avg_price);
            std::cout << "  " << symbol << ": " << quantity << " shares @ $" << avg_price 
                     << " avg (Current: $" << market_price << ", P&L: $" << position_pnl << ")" << std::endl;
        }
    }
}

std::string Portfolio::get_client_id() const { 
    return client_id; 
}

// RiskManager class IMPLEMENTATION
RiskManager::RiskManager() {
    limits.max_position_value = 50000.0;
    limits.max_daily_loss = 10000.0;
    limits.max_order_value = 25000.0;
    limits.max_order_quantity = 1000;
    limits.min_account_balance = 5000.0;
    limits.max_orders_per_minute = 20;
}

bool RiskManager::check_order_risk(const Order& order, const Portfolio& portfolio, 
                     const std::map<std::string, double>& market_prices) {
    std::lock_guard<std::mutex> lock(risk_mutex);
    
    double order_value = order.quantity * order.price;
    if (order_value > limits.max_order_value) {
        std::cout << "[RISK REJECTED] Order value $" << order_value 
                 << " exceeds limit $" << limits.max_order_value << std::endl;
        return false;
    }
    
    if (order.quantity > limits.max_order_quantity) {
        std::cout << "[RISK REJECTED] Order quantity " << order.quantity 
                 << " exceeds limit " << limits.max_order_quantity << std::endl;
        return false;
    }
    
    double total_pnl = portfolio.get_total_pnl(market_prices);
    if (total_pnl < -limits.max_daily_loss) {
        std::cout << "[RISK REJECTED] Daily loss $" << -total_pnl 
                 << " exceeds limit $" << limits.max_daily_loss << std::endl;
        return false;
    }
    
    if (portfolio.get_cash() < limits.min_account_balance) {
        std::cout << "[RISK REJECTED] Account balance $" << portfolio.get_cash() 
                 << " below minimum $" << limits.min_account_balance << std::endl;
        return false;
    }
    
    if (order.side == OrderSide::BUY && !portfolio.can_buy(order.symbol, order.quantity, order.price)) {
        std::cout << "[RISK REJECTED] Insufficient buying power" << std::endl;
        return false;
    }
    
    if (order.side == OrderSide::SELL && !portfolio.can_sell(order.symbol, order.quantity)) {
        std::cout << "[RISK REJECTED] Insufficient position to sell" << std::endl;
        return false;
    }
    
    if (order.side == OrderSide::BUY) {
        uint32_t new_position = portfolio.get_position(order.symbol) + order.quantity;
        double position_value = new_position * order.price;
        if (position_value > limits.max_position_value) {
            std::cout << "[RISK REJECTED] Position value $" << position_value 
                     << " would exceed limit $" << limits.max_position_value << std::endl;
            return false;
        }
    }
    
    if (!check_order_rate_limit(order.client_id)) {
        std::cout << "[RISK REJECTED] Order rate limit exceeded for " << order.client_id << std::endl;
        return false;
    }
    
    return true;
}

bool RiskManager::check_order_rate_limit(const std::string& client_id) {
    auto now = std::chrono::system_clock::now();
    auto& times = order_times[client_id];
    
    times.erase(std::remove_if(times.begin(), times.end(),
        [now](const auto& t) {
            return std::chrono::duration_cast<std::chrono::seconds>(now - t).count() > 60;
        }), times.end());
    
    if (times.size() >= limits.max_orders_per_minute) {
        return false;
    }
    
    times.push_back(now);
    return true;
}

void RiskManager::print_risk_status() const {
    std::lock_guard<std::mutex> lock(risk_mutex);
    std::cout << "\n=== Risk Limits ===" << std::endl;
    std::cout << "Max Position Value: $" << limits.max_position_value << std::endl;
    std::cout << "Max Daily Loss: $" << limits.max_daily_loss << std::endl;
    std::cout << "Max Order Value: $" << limits.max_order_value << std::endl;
    std::cout << "Max Order Quantity: " << limits.max_order_quantity << std::endl;
    std::cout << "Min Account Balance: $" << limits.min_account_balance << std::endl;
    std::cout << "Max Orders/Minute: " << limits.max_orders_per_minute << std::endl;
}

// MarketDataFeed class IMPLEMENTATION
MarketDataFeed::MarketDataFeed() : gen(rd()), price_change_dist(-0.015, 0.015), update_count(0) {
    current_prices["AAPL"] = 150.00;
    current_prices["GOOGL"] = 2500.00;
    current_prices["MSFT"] = 300.00;
    current_prices["TSLA"] = 800.00;
    current_prices["AMZN"] = 3200.00;
}

void MarketDataFeed::update_prices() {
    std::lock_guard<std::mutex> lock(price_mutex);
    for (auto& [symbol, price] : current_prices) {
        double change_pct = price_change_dist(gen);
        price *= (1.0 + change_pct);
        price = std::max(price, 1.0);
    }
    update_count++;
}

double MarketDataFeed::get_price(const std::string& symbol) const {
    std::lock_guard<std::mutex> lock(price_mutex);
    auto it = current_prices.find(symbol);
    return it != current_prices.end() ? it->second : 0.0;
}

std::map<std::string, double> MarketDataFeed::get_all_prices() const {
    std::lock_guard<std::mutex> lock(price_mutex);
    return current_prices;
}

uint64_t MarketDataFeed::get_update_count() const { 
    return update_count; 
}

// TradingEngine class IMPLEMENTATION
TradingEngine::TradingEngine() : running(false) {
    risk_manager = std::make_unique<RiskManager>();
    market_data = std::make_unique<MarketDataFeed>();
}

TradingEngine::~TradingEngine() {
    stop();
}

void TradingEngine::start() {
    running = true;
    
    market_thread = std::thread([this]() {
        while (running) {
            std::this_thread::sleep_for(std::chrono::seconds(3));
            market_data->update_prices();
        }
    });
    
    monitor_thread = std::thread([this]() {
        while (running) {
            std::this_thread::sleep_for(std::chrono::seconds(5));
            print_realtime_status();
        }
    });
    
    std::cout << "[ENGINE] Multi-threaded trading engine started" << std::endl;
}

void TradingEngine::stop() {
    running = false;
    if (market_thread.joinable()) market_thread.join();
    if (monitor_thread.joinable()) monitor_thread.join();
    std::cout << "[ENGINE] Trading engine stopped" << std::endl;
}

void TradingEngine::add_symbol(const std::string& symbol) {
    std::lock_guard<std::mutex> lock(engine_mutex);
    order_books[symbol] = std::make_unique<OrderBook>(symbol);
}

void TradingEngine::add_client(const std::string& client_id, double initial_cash) {
    std::lock_guard<std::mutex> lock(engine_mutex);
    portfolios[client_id] = std::make_unique<Portfolio>(client_id, initial_cash);
    std::cout << "[ENGINE] Client " << client_id << " added with $" << initial_cash << std::endl;
}

uint64_t TradingEngine::submit_order(const std::string& symbol, OrderSide side, OrderType type,
                     double price, uint32_t quantity, const std::string& client_id) {
    std::lock_guard<std::mutex> lock(engine_mutex);
    
    auto order = std::make_shared<Order>(symbol, side, type, price, quantity, client_id);
    
    if (portfolios.find(client_id) == portfolios.end()) {
        std::cout << "[ERROR] Client " << client_id << " not found!" << std::endl;
        return 0;
    }
    
    auto& portfolio = *portfolios[client_id];
    auto market_prices = market_data->get_all_prices();
    
    if (!risk_manager->check_order_risk(*order, portfolio, market_prices)) {
        order->status = OrderStatus::REJECTED;
        return order->order_id;
    }
    
    if (order_books.find(symbol) == order_books.end()) {
        add_symbol(symbol);
    }
    
    active_orders[order->order_id] = order;
    auto trades = order_books[symbol]->add_order(order);
    
    for (const auto& trade : trades) {
        process_trade(trade);
    }
    
    std::cout << "[ORDER " << order->order_id << "] " 
              << (side == OrderSide::BUY ? "BUY" : "SELL") << " "
              << quantity << " " << symbol << " @ $" << std::fixed << std::setprecision(2) << price 
              << " | Client: " << client_id 
              << " | Status: " << status_to_string(order->status) << std::endl;
    
    return order->order_id;
}

void TradingEngine::process_trade(const Trade& trade) {
    auto& buy_portfolio = *portfolios[trade.buy_client_id];
    auto& sell_portfolio = *portfolios[trade.sell_client_id];
    
    buy_portfolio.execute_buy(trade.symbol, trade.quantity, trade.price);
    sell_portfolio.execute_sell(trade.symbol, trade.quantity, trade.price);
    
    std::cout << "[TRADE " << trade.trade_id << "] " 
              << trade.symbol << " | " << trade.quantity << " @ $" 
              << std::fixed << std::setprecision(2) << trade.price 
              << " | Buyer: " << trade.buy_client_id 
              << " | Seller: " << trade.sell_client_id << std::endl;
}

void TradingEngine::print_realtime_status() {
    std::lock_guard<std::mutex> lock(engine_mutex);
    auto market_prices = market_data->get_all_prices();
    
    std::cout << "\n╔═══════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║         REAL-TIME MARKET & PORTFOLIO MONITOR             ║" << std::endl;
    std::cout << "╚═══════════════════════════════════════════════════════════╝" << std::endl;
    std::cout << "Market Updates: " << market_data->get_update_count() << std::endl;
    
    std::cout << "\n--- Market Prices ---" << std::endl;
    for (const auto& [symbol, price] : market_prices) {
        std::cout << std::fixed << std::setprecision(2);
        std::cout << "  " << symbol << ": $" << price << std::endl;
    }
    
    std::cout << "\n--- Order Book Status ---" << std::endl;
    for (const auto& [symbol, book] : order_books) {
        book->print_book_status();
    }
    
    std::cout << "\n--- Real-Time P&L Tracking ---" << std::endl;
    for (const auto& [client_id, portfolio] : portfolios) {
        std::cout << std::fixed << std::setprecision(2);
        double realized = portfolio->get_realized_pnl();
        double unrealized = portfolio->get_unrealized_pnl(market_prices);
        double total = realized + unrealized;
        std::cout << "  " << client_id << ": Realized $" << realized 
                 << " | Unrealized $" << unrealized << " | Total $" << total << std::endl;
    }
}

void TradingEngine::print_market_status() {
    std::lock_guard<std::mutex> lock(engine_mutex);
    auto market_prices = market_data->get_all_prices();
    
    std::cout << "\n=== MARKET STATUS ===" << std::endl;
    for (const auto& [symbol, price] : market_prices) {
        std::cout << symbol << ": $" << std::fixed << std::setprecision(2) << price << std::endl;
    }
    
    for (const auto& [symbol, book] : order_books) {
        book->print_book_status();
    }
}

void TradingEngine::print_all_portfolios() {
    std::lock_guard<std::mutex> lock(engine_mutex);
    auto market_prices = market_data->get_all_prices();
    for (const auto& [client_id, portfolio] : portfolios) {
        portfolio->print_portfolio(market_prices);
    }
}

void TradingEngine::print_risk_limits() {
    risk_manager->print_risk_status();
}

std::string TradingEngine::status_to_string(OrderStatus status) {
    switch(status) {
        case OrderStatus::PENDING: return "PENDING";
        case OrderStatus::PARTIAL_FILL: return "PARTIAL_FILL";
        case OrderStatus::FILLED: return "FILLED";
        case OrderStatus::CANCELLED: return "CANCELLED";
        case OrderStatus::REJECTED: return "REJECTED";
        default: return "UNKNOWN";
    }
}

void TradingEngine::run_simulation() {
    std::cout << "\n╔══════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   MULTI-THREADED ORDER MATCHING ENGINE & TRADING SIM      ║" << std::endl;
    std::cout << "║   Real-time P&L Tracking | Risk Management Framework      ║" << std::endl;
    std::cout << "╚══════════════════════════════════════════════════════════════╝\n" << std::endl;
    
    add_symbol("AAPL");
    add_symbol("GOOGL");
    add_symbol("MSFT");
    add_symbol("TSLA");
    add_symbol("AMZN");
    
    add_client("RetailTrader1", 100000);
    add_client("RetailTrader2", 150000);
    add_client("HFT_Firm", 500000);
    add_client("InstitutionalClient", 1000000);
    
    print_risk_limits();
    start();
    
    std::cout << "\n[SIMULATION] Submitting initial orders...\n" << std::endl;
    
    submit_order("AAPL", OrderSide::BUY, OrderType::LIMIT, 149.50, 100, "RetailTrader1");
    submit_order("AAPL", OrderSide::SELL, OrderType::LIMIT, 150.50, 50, "RetailTrader2");
    submit_order("AAPL", OrderSide::BUY, OrderType::MARKET, 0, 25, "HFT_Firm");
    
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    submit_order("GOOGL", OrderSide::BUY, OrderType::LIMIT, 2495.00, 10, "RetailTrader1");
    submit_order("GOOGL", OrderSide::SELL, OrderType::LIMIT, 2505.00, 15, "InstitutionalClient");
    submit_order("GOOGL", OrderSide::BUY, OrderType::LIMIT, 2500.00, 5, "HFT_Firm");
    
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    submit_order("MSFT", OrderSide::BUY, OrderType::LIMIT, 299.00, 50, "RetailTrader2");
    submit_order("MSFT", OrderSide::SELL, OrderType::LIMIT, 301.00, 75, "InstitutionalClient");
    
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    submit_order("TSLA", OrderSide::BUY, OrderType::LIMIT, 795.00, 20, "HFT_Firm");
    submit_order("TSLA", OrderSide::SELL, OrderType::LIMIT, 805.00, 30, "RetailTrader1");
    
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    std::cout << "\n[SIMULATION] Submitting market orders for immediate execution...\n" << std::endl;
    submit_order("AAPL", OrderSide::SELL, OrderType::MARKET, 0, 60, "HFT_Firm");
    submit_order("GOOGL", OrderSide::BUY, OrderType::MARKET, 0, 10, "RetailTrader2");
    
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    submit_order("AMZN", OrderSide::BUY, OrderType::LIMIT, 3190.00, 15, "InstitutionalClient");
    submit_order("AMZN", OrderSide::SELL, OrderType::LIMIT, 3210.00, 20, "RetailTrader1");
    submit_order("AMZN", OrderSide::BUY, OrderType::LIMIT, 3195.00, 10, "HFT_Firm");
    
    std::this_thread::sleep_for(std::chrono::seconds(3));
    
    std::cout << "\n[SIMULATION] Submitting aggressive orders...\n" << std::endl;
    submit_order("MSFT", OrderSide::BUY, OrderType::LIMIT, 302.00, 40, "HFT_Firm");
    submit_order("TSLA", OrderSide::SELL, OrderType::LIMIT, 794.00, 15, "RetailTrader2");
    
    std::this_thread::sleep_for(std::chrono::seconds(3));
    
    std::cout << "\n[SIMULATION] Testing risk management limits...\n" << std::endl;
    submit_order("AAPL", OrderSide::BUY, OrderType::LIMIT, 150.00, 2000, "RetailTrader1");
    
    std::this_thread::sleep_for(std::chrono::seconds(5));
    
    std::cout << "\n[SIMULATION] Final system status...\n" << std::endl;
    print_market_status();
    print_all_portfolios();
    
    std::this_thread::sleep_for(std::chrono::seconds(3));
}