#include "backend/ir_backend.h"
#include "diagnostic.h"

void IRBackend::emit(Program*, std::ostream&) {
    diagnostic::fatal("ir backend is not implemented yet");
}
