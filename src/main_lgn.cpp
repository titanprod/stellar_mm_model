#include "model.hpp"  
#include "model_writer.hpp"
#include "model_lgn.hpp"
#include <iostream>
#include <csignal>  
#include <chrono>
#include <thread>
#include <string>
#include <memory>
#include <stellar_config.hpp>

// Forward declaration and definition for signal handler
ModelWriter* global_writer = nullptr;
void signal_handler(int signal);

void signal_handler(int signal) {
    std::cout << "Shutting down ModelWriter...\n";
    if (global_writer) {
        delete global_writer;
    }
    exit(signal);
}

// check for writer
std::atomic<bool> running{true};


int main() {
    try {

         ModelWriter writer;

        std::cout << "=== Starting ModelLgn Program ===\n";
        
        // Setup signal handling
        std::signal(SIGINT, signal_handler);
        std::signal(SIGTERM, signal_handler);

        // Create ModelLgn instance
        ModelLgn model;

        std::cout << "ModelLgn starting. Press Ctrl+C to stop..." << std::endl;

        // Run the model directly in main thread
        // This will block until the model completes
        model.execute();

        std::cout << "ModelLgn stopped gracefully. Exiting." << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}