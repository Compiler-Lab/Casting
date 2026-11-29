#pragma once
#include <memory>
#include <ostream>

class Program;

enum class BackendKind {
    Legacy,
    CastingIR,
};

struct BackendOptions {
    BackendKind kind = BackendKind::Legacy; // legacy codegen default
    bool dump_ir = false;
    bool dump_mir = false;
};

class Backend {
public:
    virtual ~Backend() = default;
    virtual void emit(Program* program, std::ostream& out) = 0;
};

std::unique_ptr<Backend> make_backend(const BackendOptions& opts);
