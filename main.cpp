#include "trading_engine.h"

int main() {
    try {
        TradingEngine engine;
        engine.run_simulation();
        
        std::cout << "\n╔══════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              INTERACTIVE TRADING MODE                      ║" << std::endl;
        std::cout << "╚══════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\nCommands:" << std::endl;
        std::cout << "  buy <symbol> <quantity> <price> <client>  - Submit buy limit order" << std::endl;
        std::cout << "  sell <symbol> <quantity> <price> <client> - Submit sell limit order" << std::endl;
        std::cout << "  market_buy <symbol> <quantity> <client>   - Submit market buy order" << std::endl;
        std::cout << "  market_sell <symbol> <quantity> <client>  - Submit market sell order" << std::endl;
        std::cout << "  status      - Show current market status" << std::endl;
        std::cout << "  portfolio   - Show all portfolios with real-time P&L" << std::endl;
        std::cout << "  risk        - Show risk management limits" << std::endl;
        std::cout << "  quit        - Exit the program" << std::endl;
        
        std::string command;
        while (std::cout << "\n> " && std::getline(std::cin, command) && command != "quit") {
            std::istringstream iss(command);
            std::string action;
            iss >> action;
            
            if (action == "status") {
                engine.print_market_status();
            } else if (action == "portfolio") {
                engine.print_all_portfolios();
            } else if (action == "risk") {
                engine.print_risk_limits();
            } else if (action == "buy" || action == "sell") {
                std::string symbol, client;
                uint32_t quantity;
                double price;
                
                if (iss >> symbol >> quantity >> price >> client) {
                    OrderSide side = (action == "buy") ? OrderSide::BUY : OrderSide::SELL;
                    engine.submit_order(symbol, side, OrderType::LIMIT, price, quantity, client);
                } else {
                    std::cout << "Invalid format. Use: " << action << " <symbol> <quantity> <price> <client>" << std::endl;
                }
            } else if (action == "market_buy" || action == "market_sell") {
                std::string symbol, client;
                uint32_t quantity;
                
                if (iss >> symbol >> quantity >> client) {
                    OrderSide side = (action == "market_buy") ? OrderSide::BUY : OrderSide::SELL;
                    engine.submit_order(symbol, side, OrderType::MARKET, 0, quantity, client);
                } else {
                    std::cout << "Invalid format. Use: " << action << " <symbol> <quantity> <client>" << std::endl;
                }
            } else if (!action.empty()) {
                std::cout << "Unknown command. Type 'quit' to exit." << std::endl;
            }
        }
        
        std::cout << "\n[ENGINE] Shutting down...\n" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Fatal Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}