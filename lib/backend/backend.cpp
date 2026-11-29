#include "backend/backend.h"
#include "backend/ir_backend.h"
#include "backend/legacy_backend.h"
#include "diagnostic.h"

std::unique_ptr<Backend> make_backend(const BackendOptions& opts) {
    switch (opts.kind) {
    case BackendKind::Legacy:
        return std::make_unique<LegacyBackend>();
    case BackendKind::CastingIR:
        return std::make_unique<IRBackend>(opts);
    }
    diagnostic::fatal("unknown backend");
}
