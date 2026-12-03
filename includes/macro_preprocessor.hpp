#include "combined_include.hpp"
#include "pratt_parser.hpp"
#include "compiler_cxt.hpp"
#include "lexer.hpp"
#include "json_validator.hpp"

class  MacroPreprocessor {
    using S = JsonValidator<ordered_json>::Schema;
    using T = JsonType;
    S json_schema = {
        "", T::Object, {
            PrattParser::json_schema,
        }
    };

    Lexer& lexer;
    PrattParser pratt_parser;
    JsonValidator<ordered_json> json_validator;
    int64_t pos = 0;
    std::vector<Token>* tokens = nullptr;
    
    CompilerCxt& cxt;
    
    MacroPreprocessor(CompilerCxt& Cxt, std::filesystem::path file, Lexer& lex);
};