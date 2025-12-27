#include <iostream>
#include "order.hpp"
#include "engine.hpp"
#include <random>

Order generate_random_order(int id) {
    static std::mt19937 rng(std::random_device{}());
    std::normal_distribution<double> price_dist(100, 2);
    std::uniform_int_distribution<int> quantity_dist(1, 20);
    std::uniform_int_distribution<int> side_dist(0, 1);

    uint64_t price = static_cast<uint64_t>(price_dist(rng));
    int quantity = quantity_dist(rng);
    Side side = (side_dist(rng) == 0) ? Side::BUY : Side::SELL;

    return Order(id, price, 0, quantity, side);
}

void manual_test(Engine& engine) {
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
            Side side = (type == "buy") ? Side::BUY : Side::SELL;
            Order order = Order(id, price, timestamp, quantity, side);
            engine.match_order(order);
            std::cout << "Order processed." << std::endl;
        } else if (command == 'p'){
            engine.print_order_book();
        } else if (command == 'r'){
            int order_id;
            std::cout << "Enter order ID to remove: ";
            std::cin >> order_id;
            engine.remove_order(order_id);
            std::cout << "Order removed if it existed." << std::endl;
        } else {
            std::cout << "Unknown command." << std::endl;
        }
    }
}

void random_test(Engine& engine, int num_orders) {
    for(int i = 1; i <= num_orders; ++i){
        Order order = generate_random_order(i);
        engine.match_order(order);
    }
    engine.print_order_book_levels();
}

int main(int argc, char* argv[]) {
    Engine engine;

    if (argc < 2) {
        std::cout << "No test mode specified. Running manual test." << std::endl;
        manual_test(engine);
        return 0;
    } else if (std::string(argv[1]) == "manual") {
        std::cout << "Running manual test." << std::endl;
        manual_test(engine);
        return 0;
    } else if (std::string(argv[1]) == "random") {
        int num_orders = 1000; // default
        if (argc >= 3) {
            num_orders = std::stoi(argv[2]);
        }
        std::cout << "Running random test with " << num_orders << " orders." << std::endl;
        random_test(engine, num_orders);
        return 0;
    }

    return 0;
}