#pragma once

#include "pratt_parser.hpp"
#include "ansi_colors.hpp"
#include "ast.hpp"
#include "json_validator.hpp"
#include "lexer.hpp"
#include "error_info.hpp"

class CompilerCxt;

class Parser {
    using S = JsonValidator<ordered_json>::Schema;
    using T = JsonType;
    S json_schema{
        "",
        T::Object,
        {
            {"expr definition", T::Object, {
                {".+", T::Object, {
                    {"([rl]bp|precedence)", T::Int, {}, true},
                    {"associativity", T::String, {}, true},
                    {"(postfix bp|prefix bp)", T::Int, {}, true},
                    {"types", T::Array, {
                        {"(func call|value|prefix|infix|postfix|opening wrapper|closing wrapper|ternary separator|ternary|argument separator|expr terminator)", T::String}
                    }},
                    {"matching wrapper", T::String, {}, true}
                }}
            }},

            {"grammar", T::Object, {
                {"(statement rules|variables)", T::Object, {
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
                    }}
                }}
            }}
        }
    };

public:
    struct Rule;

    struct TokenRule : RuleBase {
        std::string capture_name;
        bool repeat = 0;
        Rule* var = nullptr;
        std::unique_ptr<TokenRule> separator = nullptr;

        TokenRule copy() {
            TokenRule result;
            result.id = id;
            result.label = label;
            result.capture_name = capture_name;
            result.repeat = repeat;
            result.var = var;
            if (separator) {
                result.separator = std::make_unique<TokenRule>(separator->copy());
            }
            return result;
        }

        bool is_variable_statement(Parser* parser) {
            for (auto& var : parser->variable_sub_statements) {
                if (var.statement == label) {
                    this->var = &var;
                    return true;
                }
            }
            return false;
        }

        TokenRule() = default;
    };

    struct Rule {
        std::string statement;
        std::vector<TokenRule> pattern;
        int parent_i = -1;   // index in grammar rules

        std::string stringify_pattern() {
            std::string out;
            out += "[";
            for (auto& token : pattern) {
                out += token.label + ", ";
            }
            out += "]";
            return out;
        }
    };

    struct StmtMatch {
        bool valid = false;
        size_t size = 0;
        std::vector<std::unique_ptr<ASTNode>> exprs; 
        std::vector<std::unique_ptr<ASTNode>> sub_stmts;
        std::unordered_map<std::string, std::unique_ptr<ASTNode>> captures;

        ErrorInfo error;

        std::string statement;

        StmtMatch() = default;

        StmtMatch(const StmtMatch&) = delete;
        StmtMatch& operator=(const StmtMatch&) = delete;

        StmtMatch(StmtMatch&&) noexcept = default;
        StmtMatch& operator=(StmtMatch&&) noexcept = default;
    };
        
    PrattParser pratt_parser;
    JsonValidator<ordered_json> json_validator;

    Lexer& lexer;

    std::vector<Rule> grammar_rules;
    
    std::vector<Rule> variable_sub_statements;

    int64_t pos = 0;
    std::vector<Token>* tokens = nullptr;

    CompilerCxt& cxt;

    Parser::TokenRule make_token_base(Lexer &lexer, std::string token);

    void add_seq_tokens(ordered_json &sequence, Parser::Rule &rule);

    void parse_grammar_rule(ordered_json &pattern, const std::string &statement_str, std::vector<Parser::Rule> &rules, int seq_i);

    void parse_grammar_rules(ordered_json &grammar, std::vector<Parser::Rule> &rules);

    Parser(
        CompilerCxt &cxt,
        std::filesystem::path file,
        Lexer &lexer,
        std::vector<PrattParser::Rule> pratt_rules = {});

    void repeat(StmtMatch &result, TokenRule &repeat_token, bool use_separator, TokenRule *stop_token, TokenRule *separator_token);

    Parser::StmtMatch try_all_statements(std::vector<Parser::Rule> &rules, bool error_enabled = 1);

    void match_token(StmtMatch &result, TokenRule &exp_token, Token &token);

    Parser::StmtMatch match_stmt(Rule &rule);

    ASTNode convert_match(StmtMatch *match);

    ASTNode convert_token(Token *token);

    std::vector<ASTNode> run(std::vector<Token> *input);
};
