#pragma once
#include "backend/backend.h"

class IRBackend final : public Backend {
public:
    explicit IRBackend(BackendOptions opts) : opts_(opts) {}
    void emit(Program* program, std::ostream& out) override;

private:
    BackendOptions opts_;
};
