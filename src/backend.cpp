#include "backend.h"
#include <iostream>

std::string BackendLogic::ProcessMessage(const std::string& input_msg) {
    std::cout << "Backend: Processing '" << input_msg << "'" << std::endl;
    return "Processed: " + input_msg;
}

int BackendLogic::GetNextNumber(int start, int current_step) {
    return start + current_step;
}