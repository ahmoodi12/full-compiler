#include "macro_preprocessor.hpp"

MacroPreprocessor::MacroPreprocessor(CompilerCxt& Cxt, std::filesystem::path file, Lexer& lex) : cxt(Cxt), lexer(lex), json_validator(cxt, json_schema), pratt_parser(cxt, {}, pos) {
        ordered_json data = load_and_validate_json<ordered_json>(cxt, file, json_validator);

            pratt_parser.load_json(data, lexer);
    }
