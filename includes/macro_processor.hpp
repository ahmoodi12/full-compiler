#include "pratt_parser.hpp"
#include "parser.hpp"
#include "compiler_cxt.hpp"
#include "lexer.hpp"
#include "json_validator.hpp"
#include "json.hpp"
#include "grammar_loader.hpp"

#include <unordered_set>

class  MacroProcessor {
public:
    Parser macro_parser;
    PrattParser pratt_parser;
    CompilerCxt& cxt;
    Lexer& lexer;
    int64_t pos = 0;

    // think about making the captures and types predefined in the stmts
    using T = JsonType;
    using S = JsonValidator<ordered_json>::Schema;
    std::vector<S> macro_fields = [this]() {
        std::vector<S> fields = macro_parser.grammar_loader->json_schema.fields;
        fields.push_back(S{"properties", T::Object, {
            S{".+", T::Object, {
                S{"types", T::Array, {
                    S{"(include|define)", T::String}
                }},
                S{"(filename|name capture|value capture)", T::String, {}, true},
                S{"path wrapper", T::Array, {
                    S{"", T::String},
                    S{"", T::String}
                }, true}
            }}
        }});
        return fields;
    }();

    S json_schema {
        "", T::Object, {
            //PrattParser::json_schema,
            {"macros", T::Object, {
                macro_fields
            }}
        }
    };   

    struct Macro {
        Parser::Rule* statement_rule = nullptr;
    };

    struct IncludeMacro : Macro {
        std::string filename_capture;
        std::array<std::string, 2> path_wrapper;
    };

    struct DefineMacro : Macro {
        std::string name_capture;
        std::string value_capture;
    };

    IncludeMacro include_macro;
    DefineMacro define_macro;

    JsonValidator<ordered_json> json_validator;
    std::vector<Token>* tokens = nullptr;
    std::unordered_set<std::string> start_tokens;   // start tokens to the macros

    void find_start_toks();

    MacroProcessor(CompilerCxt &Cxt, Lexer &lex, std::filesystem::path file, std::filesystem::path pratt_file);

    std::vector<Token> run(std::vector<Token> *input);

};