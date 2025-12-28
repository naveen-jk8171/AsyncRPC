#pragma once
#include "state_machine.h"

class BackendLogic : public StateMachine {
public:
    std::string ProcessMessage(const std::string& input_msg) override;
    int GetNextNumber(int start, int current_step) override;
};