#include "backend/backend.h"
#include "context.h"
#include "parser.h"
#include "tokenize.h"
#include "utils.h"
#include <cstdlib>

int main(int argc, char** argv) {
    CliOptions clis = parse_args(argc, argv);
    ASTContext ctx;
    Token* token = TokenizeFile(clis.input_path, ctx);
    Parser parser(token, ctx);
    Program* program_translation_unit = parser.parse(clis.input_path);
    OutputStream os(clis.output_path);
    auto backend = make_backend(clis.backend);
    backend->emit(program_translation_unit, os.get());
    os.flush_and_check(clis.output_path);
    return 0;
}
