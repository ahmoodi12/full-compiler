#pragma once

#include "compiler_cxt.hpp"
#include "json_validator.hpp"
#include "parser.hpp"

class GrammarLoader {
public:
    CompilerCxt& cxt;
    Parser& parser;

    using T = JsonType;
    JsonValidator<ordered_json>::Schema json_schema{
        "",
        T::Object,
        {
            {"grammar", T::Object, {
                {"(statements|variables)", T::Object, {
                    {".+", T::Object, {
                        {"pattern", T::Array, {
                            {"", T::Object, {
                                {"optional", T::Array, {
                                    // token OR capture name: token
                                    {".+", T::String, {}, true},
                                    {".+", T::Object, {
                                        {".+", T::String, {}, true},
                                    }, true}
                                }, true},

                                {"(repeat|separator)", T::String, {}, true}
                            }},
                            
                            {"", T::Array, {
                                // token OR capture name: token
                                {".+", T::String, {}, true},
                                {".+", T::Object, {
                                    {".+", T::String, {}, true},
                                }, true}
                            }, true}
                        }}
                    }, true}
                }}
            }}
        }
    };

    JsonValidator<ordered_json> json_validator;

    Parser::TokenRule make_token_base(Lexer &lexer, std::string token);

    void add_seq_tokens(ordered_json &sequence, Parser::Rule &rule);

    void parse_grammar_rule(ordered_json &pattern, const std::string &statement_str, std::vector<Parser::Rule> &rules, int seq_i);

    void parse_grammar_rules(ordered_json &grammar, std::vector<Parser::Rule> &rules);

    void load_json(ordered_json data);

    void load_file(std::filesystem::path &file);

    GrammarLoader(CompilerCxt& Cxt, Parser& parent);
};