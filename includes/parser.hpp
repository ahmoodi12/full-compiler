#pragma once

#include "pratt_parser.hpp"
#include "ast.hpp"
#include "json_validator.hpp"
#include "lexer.hpp"
#include "error_info.hpp"
#include "compiler_cxt.hpp"

#include <unordered_set>
#include <memory>

class GrammarLoader;

class Parser {
public:
    PrattParser pratt_parser;

    struct Rule;

    struct TokenRule : RuleBase {
        std::string capture_name;
        bool repeat = 0;
        std::vector<TokenRule> options;

        // means a variable/other rule
        Rule* rule = nullptr;
        std::unique_ptr<TokenRule> separator = nullptr;

        TokenRule copy() {
            std::vector<TokenRule> options_copy;
            for (auto& option : options) {
                options_copy.push_back(option.copy());
            }
            TokenRule result;
            result.id = id;
            result.label = label;
            result.capture_name = capture_name;
            result.options = std::move(options_copy);
            result.repeat = repeat;
            result.rule = rule;
            if (separator) {
                result.separator = std::make_unique<TokenRule>(separator->copy());
            }
            return result;
        }

        bool is_from_rules(std::vector<Rule>& rules) {
            for (auto& rule : rules) {
                if (rule.statement == label) {
                    this->rule = &rule;
                    return true;
                }
            }
            return false;
        }

        bool is_statement(Parser* parser) {
            return is_from_rules(parser->variable_sub_statements) || is_from_rules(parser->grammar_rules);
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

        int64_t start_pos = -1;

        StmtMatch() = default;

        StmtMatch(const StmtMatch&) = delete;
        StmtMatch& operator=(const StmtMatch&) = delete;

        StmtMatch(StmtMatch&&) noexcept = default;
        StmtMatch& operator=(StmtMatch&&) noexcept = default;
    };
        
    std::unique_ptr<GrammarLoader> grammar_loader;
    
    Lexer& lexer;

    std::vector<Rule> grammar_rules;
    
    std::vector<Rule> variable_sub_statements;

    int64_t pos = 0;
    std::vector<Token>* tokens = nullptr;

    CompilerCxt& cxt;

    Parser::Rule *find_rule(std::string stmt);

    Parser(CompilerCxt &Cxt, Lexer &lex, std::filesystem::path file = "", std::filesystem::path pratt_file = "");

    ~Parser();
    
    void load_json(ordered_json data);

    void repeat(StmtMatch &result, TokenRule &repeat_token, bool use_separator, TokenRule *stop_token, TokenRule *separator_token);

    Parser::StmtMatch try_all_statements(std::vector<Parser::Rule> &rules, bool error_enabled = 1);

    void match_token(StmtMatch &result, TokenRule &exp_token, Token &token, TokenRule* next_token = nullptr);

    void match_token(StmtMatch &result, std::vector<Parser::TokenRule> &pattern, int exp_tok_i, Token &token);

    Parser::StmtMatch match_stmt(Rule &rule);

    ASTNode convert_match(StmtMatch *match);

    ASTNode convert_token(Token *token);

    std::vector<ASTNode> run(std::vector<Token> *input);

    std::vector<StmtMatch> get_matches(std::vector<Token> *input, std::unordered_set<std::string> *start_tokens);
};
