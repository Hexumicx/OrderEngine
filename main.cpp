#include <iostream>
#include "order.hpp"
#include "engine.hpp"

int main() {
    Engine engine;
    std::cout << "Order matching engine initialized." << std::endl;
    int id = 0;
    while(true){
        char command;
        std::cout << "Enter command (n: new order, q: quit): ";
        std::cin >> command;
        if(command == 'q'){
            break;
        } else if(command == 'n'){
            id++;
            int price, quantity;
            float timestamp;
            std::string type;
            std::cout << "Enter order details (price timestamp quantity type): ";
            std::cin >> price >> timestamp >> quantity >> type;
            Order order(id, price, timestamp, quantity, type);
            engine.match_order(order);
            std::cout << "Order processed." << std::endl;
        } else {
            std::cout << "Unknown command." << std::endl;
        }
    }

    return 0;
}