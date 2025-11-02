#include "trading_engine.h"

// Copy all your classes here or include your header file
// For now, assuming they're in the same file or properly included

class TestFramework {
private:
    int tests_passed = 0;
    int tests_failed = 0;
    std::string current_test_suite;

public:
    void start_suite(const std::string& name) {
        current_test_suite = name;
        std::cout << "\n╔════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║  Testing: " << name << std::string(45 - name.length(), ' ') << "║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════╝\n" << std::endl;
    }

    void assert_true(bool condition, const std::string& test_name) {
        if (condition) {
            std::cout << "✓ PASS: " << test_name << std::endl;
            tests_passed++;
        } else {
            std::cout << "✗ FAIL: " << test_name << std::endl;
            tests_failed++;
        }
    }

    void assert_equal(double actual, double expected, const std::string& test_name, double epsilon = 0.01) {
        if (std::abs(actual - expected) < epsilon) {
            std::cout << "✓ PASS: " << test_name << std::endl;
            tests_passed++;
        } else {
            std::cout << "✗ FAIL: " << test_name << " (Expected: " << expected 
                     << ", Got: " << actual << ")" << std::endl;
            tests_failed++;
        }
    }

    void print_summary() {
        std::cout << "\n╔════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║  TEST SUMMARY                                          ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "Total Tests: " << (tests_passed + tests_failed) << std::endl;
        std::cout << "✓ Passed: " << tests_passed << std::endl;
        std::cout << "✗ Failed: " << tests_failed << std::endl;
        
        if (tests_failed == 0) {
            std::cout << "\nAll tests passed!\n" << std::endl;
        } else {
            std::cout << "\n⚠️  Some tests failed. Please review.\n" << std::endl;
        }
    }

    bool all_passed() const { return tests_failed == 0; }
};

// Test Suite 1: Order Book Basic Operations
void test_order_book_basics() {
    TestFramework test;
    test.start_suite("Order Book Basic Operations");

    OrderBook book("TEST");

    // Test 1: Empty order book
    test.assert_equal(book.get_best_bid(), 0.0, "Empty book has no best bid");
    test.assert_equal(book.get_best_ask(), 0.0, "Empty book has no best ask");

    // Test 2: Add buy order
    auto buy_order = std::make_shared<Order>("TEST", OrderSide::BUY, OrderType::LIMIT, 100.0, 50, "Client1");
    book.add_order(buy_order);
    test.assert_equal(book.get_best_bid(), 100.0, "Best bid updates correctly");
    test.assert_equal(book.get_bid_depth(), 1, "Bid depth is 1");

    // Test 3: Add sell order
    auto sell_order = std::make_shared<Order>("TEST", OrderSide::SELL, OrderType::LIMIT, 101.0, 50, "Client2");
    book.add_order(sell_order);
    test.assert_equal(book.get_best_ask(), 101.0, "Best ask updates correctly");
    test.assert_equal(book.get_ask_depth(), 1, "Ask depth is 1");

    // Test 4: Spread calculation
    double spread = book.get_best_ask() - book.get_best_bid();
    test.assert_equal(spread, 1.0, "Bid-ask spread is correct");

    test.print_summary();
}

// Test Suite 2: Order Matching Logic
void test_order_matching() {
    TestFramework test;
    test.start_suite("Order Matching Logic");

    OrderBook book("TEST");

    // Test 1: Limit order doesn't match when prices don't cross
    auto buy1 = std::make_shared<Order>("TEST", OrderSide::BUY, OrderType::LIMIT, 100.0, 50, "Buyer1");
    auto sell1 = std::make_shared<Order>("TEST", OrderSide::SELL, OrderType::LIMIT, 101.0, 50, "Seller1");
    
    auto trades1 = book.add_order(buy1);
    test.assert_true(trades1.empty(), "No trade when bid < ask");
    
    auto trades2 = book.add_order(sell1);
    test.assert_true(trades2.empty(), "Still no trade when spread exists");

    // Test 2: Aggressive order crosses spread
    auto aggressive_buy = std::make_shared<Order>("TEST", OrderSide::BUY, OrderType::LIMIT, 101.0, 30, "AggressiveBuyer");
    auto trades3 = book.add_order(aggressive_buy);
    test.assert_true(!trades3.empty(), "Trade occurs when buy crosses ask");
    test.assert_equal(trades3[0].quantity, 30, "Trade quantity is correct");
    test.assert_equal(trades3[0].price, 101.0, "Trade price matches resting order");

    // Test 3: Partial fill
    test.assert_equal(sell1->filled_quantity, 30, "Sell order partially filled");
    test.assert_true(sell1->status == OrderStatus::PARTIAL_FILL, "Order status is PARTIAL_FILL");

    // Test 4: Market order execution
    OrderBook book2("TEST2");
    auto resting_sell = std::make_shared<Order>("TEST2", OrderSide::SELL, OrderType::LIMIT, 50.0, 100, "Seller");
    book2.add_order(resting_sell);
    
    auto market_buy = std::make_shared<Order>("TEST2", OrderSide::BUY, OrderType::MARKET, 0, 75, "MarketBuyer");
    auto trades4 = book2.add_order(market_buy);
    test.assert_true(!trades4.empty(), "Market order executes immediately");
    test.assert_equal(trades4[0].quantity, 75, "Market order fills requested quantity");
    test.assert_true(market_buy->status == OrderStatus::FILLED, "Market order is FILLED");

    test.print_summary();
}

// Test Suite 3: Portfolio Management
void test_portfolio_management() {
    TestFramework test;
    test.start_suite("Portfolio Management");

    Portfolio portfolio("TestClient", 100000.0);

    // Test 1: Initial state
    test.assert_equal(portfolio.get_cash(), 100000.0, "Initial cash is correct");
    test.assert_equal(portfolio.get_realized_pnl(), 0.0, "Initial P&L is zero");

    // Test 2: Buy execution
    test.assert_true(portfolio.can_buy("AAPL", 100, 150.0), "Has buying power");
    portfolio.execute_buy("AAPL", 100, 150.0);
    test.assert_equal(portfolio.get_cash(), 85000.0, "Cash reduced after buy");
    test.assert_equal(portfolio.get_position("AAPL"), 100, "Position updated correctly");

    // Test 3: Sell execution with profit
    portfolio.execute_sell("AAPL", 50, 160.0);
    test.assert_equal(portfolio.get_position("AAPL"), 50, "Position reduced after sell");
    test.assert_equal(portfolio.get_realized_pnl(), 500.0, "Realized P&L calculated correctly");
    test.assert_equal(portfolio.get_cash(), 93000.0, "Cash increased after sell");

    // Test 4: Sell remaining position with loss
    portfolio.execute_sell("AAPL", 50, 145.0);
    test.assert_equal(portfolio.get_position("AAPL"), 0, "Position fully closed");
    test.assert_equal(portfolio.get_realized_pnl(), 250.0, "Total P&L includes loss");

    // Test 5: Unrealized P&L calculation
    Portfolio portfolio2("TestClient2", 100000.0);
    portfolio2.execute_buy("MSFT", 100, 300.0);
    
    std::map<std::string, double> market_prices = {{"MSFT", 310.0}};
    double unrealized = portfolio2.get_unrealized_pnl(market_prices);
    test.assert_equal(unrealized, 1000.0, "Unrealized P&L calculated correctly");

    // Test 6: Average cost calculation with multiple buys
    Portfolio portfolio3("TestClient3", 100000.0);
    portfolio3.execute_buy("GOOGL", 10, 2500.0);
    portfolio3.execute_buy("GOOGL", 10, 2600.0);
    
    market_prices["GOOGL"] = 2550.0;
    double unrealized2 = portfolio3.get_unrealized_pnl(market_prices);
    // Average cost = (10*2500 + 10*2600) / 20 = 2550, so P&L = 0
    test.assert_equal(unrealized2, 0.0, "Average cost basis calculated correctly", 1.0);

    test.print_summary();
}

// Test Suite 4: Risk Management
void test_risk_management() {
    TestFramework test;
    test.start_suite("Risk Management");

    RiskManager risk;
    Portfolio portfolio("TestClient", 100000.0);
    std::map<std::string, double> market_prices = {{"AAPL", 150.0}};

    // Test 1: Valid order passes
    Order valid_order("AAPL", OrderSide::BUY, OrderType::LIMIT, 150.0, 100, "TestClient");
    test.assert_true(risk.check_order_risk(valid_order, portfolio, market_prices), 
                    "Valid order passes risk check");

    // Test 2: Excessive order value rejected
    Order large_order("AAPL", OrderSide::BUY, OrderType::LIMIT, 150.0, 200, "TestClient");
    test.assert_true(!risk.check_order_risk(large_order, portfolio, market_prices), 
                    "Large order rejected");

    // Test 3: Excessive quantity rejected
    Order qty_order("AAPL", OrderSide::BUY, OrderType::LIMIT, 10.0, 1500, "TestClient");
    test.assert_true(!risk.check_order_risk(qty_order, portfolio, market_prices), 
                    "High quantity order rejected");

    // Test 4: Insufficient buying power rejected
    Order expensive_order("AAPL", OrderSide::BUY, OrderType::LIMIT, 1000.0, 200, "TestClient");
    test.assert_true(!risk.check_order_risk(expensive_order, portfolio, market_prices), 
                    "Order exceeding buying power rejected");

    // Test 5: Selling non-existent position rejected
    Order sell_order("MSFT", OrderSide::SELL, OrderType::LIMIT, 300.0, 100, "TestClient");
    test.assert_true(!risk.check_order_risk(sell_order, portfolio, market_prices), 
                    "Short selling rejected");

    // Test 6: Low balance account rejected
    Portfolio poor_portfolio("PoorClient", 3000.0);
    Order order_low_balance("AAPL", OrderSide::BUY, OrderType::LIMIT, 150.0, 10, "PoorClient");
    test.assert_true(!risk.check_order_risk(order_low_balance, poor_portfolio, market_prices), 
                    "Low balance account rejected");

    test.print_summary();
}

// Test Suite 5: Price-Time Priority
void test_price_time_priority() {
    TestFramework test;
    test.start_suite("Price-Time Priority Matching");

    OrderBook book("TEST");

    // Add multiple orders at different prices and times
    auto buy1 = std::make_shared<Order>("TEST", OrderSide::BUY, OrderType::LIMIT, 100.0, 50, "Buyer1");
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    auto buy2 = std::make_shared<Order>("TEST", OrderSide::BUY, OrderType::LIMIT, 101.0, 50, "Buyer2");
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    auto buy3 = std::make_shared<Order>("TEST", OrderSide::BUY, OrderType::LIMIT, 100.0, 50, "Buyer3");

    book.add_order(buy1);
    book.add_order(buy2);
    book.add_order(buy3);

    // Test 1: Best price is at top
    test.assert_equal(book.get_best_bid(), 101.0, "Best bid is highest price");

    // Test 2: Sell order matches best price first
    auto sell = std::make_shared<Order>("TEST", OrderSide::SELL, OrderType::LIMIT, 100.0, 50, "Seller");
    auto trades = book.add_order(sell);
    
    test.assert_true(!trades.empty(), "Trade executed");
    test.assert_true(trades[0].buy_order_id == buy2->order_id, "Best price order matched first");
    test.assert_equal(trades[0].price, 101.0, "Trade at best price");

    // Test 3: After best price removed, next best is available
    test.assert_equal(book.get_best_bid(), 100.0, "Next best bid available");

    // Test 4: Time priority at same price
    auto sell2 = std::make_shared<Order>("TEST", OrderSide::SELL, OrderType::LIMIT, 99.0, 50, "Seller2");
    auto trades2 = book.add_order(sell2);
    
    test.assert_true(trades2[0].buy_order_id == buy1->order_id, 
                    "Earlier order at same price matched first (time priority)");

    test.print_summary();
}

// Test Suite 6: Multi-Symbol Trading
void test_multi_symbol_trading() {
    TestFramework test;
    test.start_suite("Multi-Symbol Trading");

    Portfolio portfolio("Trader", 200000.0);
    
    // Execute trades across multiple symbols
    portfolio.execute_buy("AAPL", 100, 150.0);
    portfolio.execute_buy("GOOGL", 20, 2500.0);
    portfolio.execute_buy("MSFT", 50, 300.0);

    // Test 1: Multiple positions tracked
    test.assert_equal(portfolio.get_position("AAPL"), 100, "AAPL position correct");
    test.assert_equal(portfolio.get_position("GOOGL"), 20, "GOOGL position correct");
    test.assert_equal(portfolio.get_position("MSFT"), 50, "MSFT position correct");

    // Test 2: Cash correctly reduced
    double expected_cash = 200000.0 - (100*150 + 20*2500 + 50*300);
    test.assert_equal(portfolio.get_cash(), expected_cash, "Cash reduced across all purchases");

    // Test 3: Portfolio value calculation
    std::map<std::string, double> prices = {
        {"AAPL", 160.0},
        {"GOOGL", 2600.0},
        {"MSFT", 310.0}
    };
    
    double portfolio_value = portfolio.calculate_portfolio_value(prices);
    double expected_value = expected_cash + (100*160 + 20*2600 + 50*310);
    test.assert_equal(portfolio_value, expected_value, "Portfolio value calculated correctly");

    // Test 4: Aggregate P&L across symbols
    double total_pnl = portfolio.get_unrealized_pnl(prices);
    double expected_pnl = 100*(160-150) + 20*(2600-2500) + 50*(310-300);
    test.assert_equal(total_pnl, expected_pnl, "Total P&L across symbols correct");

    test.print_summary();
}

// Test Suite 7: Edge Cases
void test_edge_cases() {
    TestFramework test;
    test.start_suite("Edge Cases & Corner Scenarios");

    // Test 1: Zero quantity order
    OrderBook book1("TEST");
    auto zero_order = std::make_shared<Order>("TEST", OrderSide::BUY, OrderType::LIMIT, 100.0, 0, "Client");
    auto trades1 = book1.add_order(zero_order);
    test.assert_true(zero_order->is_complete(), "Zero quantity order is complete");

    // Test 2: Very large numbers
    Portfolio big_portfolio("BigClient", 1e10);
    test.assert_true(big_portfolio.can_buy("STOCK", 1000000, 10000.0), "Handles large numbers");

    // Test 3: Exact match
    OrderBook book2("TEST");
    auto exact_buy = std::make_shared<Order>("TEST", OrderSide::BUY, OrderType::LIMIT, 100.0, 50, "Buyer");
    auto exact_sell = std::make_shared<Order>("TEST", OrderSide::SELL, OrderType::LIMIT, 100.0, 50, "Seller");
    book2.add_order(exact_buy);
    auto trades2 = book2.add_order(exact_sell);
    
    test.assert_equal(trades2[0].quantity, 50, "Exact quantity match");
    test.assert_true(exact_buy->is_complete(), "Buy order fully filled");
    test.assert_true(exact_sell->is_complete(), "Sell order fully filled");

    // Test 4: Market order with empty book
    OrderBook empty_book("TEST");
    auto market_empty = std::make_shared<Order>("TEST", OrderSide::BUY, OrderType::MARKET, 0, 100, "Buyer");
    auto trades3 = empty_book.add_order(market_empty);
    test.assert_true(trades3.empty(), "Market order doesn't execute on empty book");

    test.print_summary();
}

int main() {
    std::cout << "\n";
    std::cout << "╔══════════════════════════════════════════════════════════════╗\n";
    std::cout << "║    TRADING ENGINE TEST SUITE                                 ║\n";
    std::cout << "║    Comprehensive Testing for Order Matching & Risk Mgmt      ║\n";
    std::cout << "╚══════════════════════════════════════════════════════════════╝\n";

    // Run all test suites
    test_order_book_basics();
    test_order_matching();
    test_portfolio_management();
    test_risk_management();
    test_price_time_priority();
    test_multi_symbol_trading();
    test_edge_cases();

    std::cout << "\nAll test suites completed!\n" << std::endl;
    
    return 0;
}