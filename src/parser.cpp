#include "parser.hpp"
#include "json_validator.hpp"
#include "lexer.hpp"
#include "utils.hpp"
#include "grammar_loader.hpp"

Parser::~Parser() = default;

Parser::Parser(
        CompilerCxt& Cxt, 
        Lexer& lex,
        std::filesystem::path file,
        std::filesystem::path pratt_file) 
        : cxt(Cxt), pratt_parser(Cxt, pos, lex, pratt_file), lexer(lex) {
    grammar_loader = std::make_unique<GrammarLoader>(
        cxt,
        *this
    );

    if (file.empty()) return;
  
    grammar_loader->load_file(file);
}

void Parser::load_json(ordered_json data) {
    grammar_loader->load_json(data);
}

Parser::Rule* Parser::find_rule(std::string stmt) {
    for (auto& rule : grammar_rules) {
        if (rule.statement == stmt) {
            return &rule;
        }
    }
    return nullptr;
}

void Parser::repeat(StmtMatch& result, TokenRule& repeat_token, bool use_separator, TokenRule* stop_token, TokenRule* separator_token) {
    result.valid = false;
    bool first = true;
    bool got_separator = false;
    while (!eof(this)) {  
        if (stop_token) {
            StmtMatch stop_match;
            match_token(stop_match, *stop_token, peek(this));

            if (stop_match.valid) {
                if (got_separator) {
                    result.error.message = "expected a '" + repeat_token.label + "' after the separator but got a '" + peek(this).label + "'";
                    result.error.loc = tokens->at(pos).loc;
                    result.valid = false;
                    return;
                }
                result.valid = true;
                result.error = {};
                return;
            }
        }        
        
        if (use_separator && !first) {
            StmtMatch sep_match;
            Token& sep_token = peek(this);
            match_token(sep_match, *separator_token, peek(this));

            if (!sep_match.valid) {
                result.error.message = "expected a '" + separator_token->label + "' or '" + stop_token->label + "' but got a '" + sep_token.label + "'.";
                result.error.loc = sep_token.loc;
                return;
            } else {           
                got_separator = true;
            }
        }
        first = false;

        match_token(result, repeat_token, peek(this));

        if (!result.valid) {
            if (got_separator) {
                result.error.context.push_back(
                    ErrorInfo{"expected a '" + repeat_token.label + "' after the separator but got a '" + peek(this).label + "'", tokens->at(pos).loc});
            }
            return;
        }
        got_separator = false;
    }

    result.valid = false;
    result.error.message = "expected a '" + stop_token->label + "' but the file ended";
    result.error.loc = tokens->back().loc;
}

// TODO add optional printing of all the other statement errors, useful for debugging
Parser::StmtMatch Parser::try_all_statements(std::vector<Parser::Rule>& rules, bool error_enabled) {
    int longest_match_i = -1;
    int longest_valid_match_i = -1;
    int longest_match_size = 0;
    int longest_valid_match_size = 0;

    std::vector<StmtMatch> matches;
    matches.reserve(rules.size());
    for (auto& rule : rules) {
        StmtMatch match = match_stmt(rule); 
        if (match.size >= longest_match_size) {
            longest_match_i = matches.size();
            longest_match_size = match.size;
        }

        if (match.size >= longest_valid_match_size && match.valid) {
            longest_valid_match_i = matches.size(); 
            longest_valid_match_size = match.size;
        }

        matches.push_back(std::move(match));
    }

    if (longest_valid_match_i > -1) {
        StmtMatch& longest_valid_match = matches[longest_valid_match_i];
        pos += longest_valid_match.size;
        return std::move(longest_valid_match);

    } else if (longest_match_i > -1) {
        StmtMatch& longest_match = matches[longest_match_i];
        if (error_enabled){
            longest_match.error.context.push_back(ErrorInfo{"assumed the statement is a '" + longest_match.statement + "'."});
            utils::error(longest_match.error, cxt, false, true);
        }
        return std::move(longest_match);
    }
    return {};
}

void Parser::match_token(StmtMatch& result, TokenRule& exp_token, Token& token, TokenRule* next_token) {
    if (exp_token.label == "__expr__") {
        PrattParser::ExprResult expr = pratt_parser.parse_expr(0, next_token);
        if (!PrattParser::valid_expr(expr)) {
            result.error = expr.error;
            goto failed;
        }
        
        std::unique_ptr<ASTNode> node = std::make_unique<ASTNode>(std::move(expr.node));
        if (!exp_token.capture_name.empty()) {
            result.captures[exp_token.capture_name] = std::move(node);
        } else {
            result.exprs.push_back(std::move(node));
        }
        
    } else if (exp_token.label == "__stmt__") {
        StmtMatch stmt = try_all_statements(grammar_rules, false);
        if (!stmt.valid) {
            result.error = stmt.error;
            goto failed;
        }

        std::unique_ptr<ASTNode> node = std::make_unique<ASTNode>(convert_match(&stmt));
        if (!exp_token.capture_name.empty()) {
            result.captures[exp_token.capture_name] = std::move(node);
        } else {
            result.sub_stmts.push_back(std::move(node));
        }


    } else if (exp_token.id != -1) {
        if (token.id != exp_token.id) {
            result.error.message = "expected a '" + exp_token.label + "', got a '" + token.label + "'";
            result.error.loc = token.loc;
            goto failed; 
        }
        
        consume(this);
        
        if (!exp_token.capture_name.empty()) {
            result.captures[exp_token.capture_name] = std::make_unique<ASTNode>(convert_token(&token));
        }

    } else {
        // means it's a variable/other rule
        if (!exp_token.rule){
            result.error.message = "unknown token '" + exp_token.label + "' from expected pattern."; 
            result.error.loc = token.loc;
            goto failed;
        }

        StmtMatch match = match_stmt(*exp_token.rule);

        if (!match.valid) {
            result.error = match.error;
            goto failed;
        }

        pos += match.size;

        if (!exp_token.capture_name.empty()) {
            result.captures[exp_token.capture_name] = std::make_unique<ASTNode>(convert_match(&match));
        } else {
            result.sub_stmts.push_back(std::make_unique<ASTNode>(convert_match(&match)));
        }    
    }

    result.valid = true;
    return;

    failed: 
    result.valid = false;
}


Parser::StmtMatch Parser::match_stmt(Rule& rule) {
    size_t start_pos = pos;
    StmtMatch result;

    for (int exp_tok_i = 0; exp_tok_i < rule.pattern.size(); exp_tok_i++) {
        auto& exp_token = rule.pattern[exp_tok_i];
        if (eof(this)) {
            result.error.message = "expected '" + exp_token.label + "' got the file ended.";
            result.error.loc = tokens->back().loc;
            goto failed;
        }
        auto& token = peek(this);

        if (!exp_token.options.empty()){
            std::vector<StmtMatch> matches;
            bool matched_option = false;
            for (auto& option : exp_token.options) {
                StmtMatch option_match;
                match_token(option_match, option, token, (exp_tok_i + 1 < rule.pattern.size() ? &rule.pattern[exp_tok_i + 1] : nullptr));
                if (option_match.valid) {
                    pos += option_match.size;
                    matched_option = true;
                    if (!exp_token.capture_name.empty()) {
                        result.captures[exp_token.capture_name] = std::make_unique<ASTNode>(convert_match(&option_match));
                    } else {
                        result.sub_stmts.push_back(std::make_unique<ASTNode>(convert_match(&option_match)));
                    }
                }
                matches.push_back(std::move(option_match));
            }

            if (!matched_option) {
                result.error.message = "expected one of the following options for '" + exp_token.label + "' but got a '" + token.label + "'";
                result.error.loc = token.loc;
                for (auto& match : matches) {
                    if (!match.valid) {
                        result.error.context.push_back(std::move(match.error));
                    }
                }
                goto failed;
            }
        }

        if (exp_token.repeat) {
            TokenRule* stop_token = nullptr;
            if (exp_tok_i + 1 < rule.pattern.size()) {
                stop_token = &rule.pattern[++exp_tok_i];
            }

            repeat(result, exp_token, exp_token.separator != nullptr, stop_token,
                exp_token.separator ? exp_token.separator.get() : nullptr);

            if (!result.valid) {
                goto failed;
            }
            
            continue;
        }

        match_token(result, exp_token, token, (exp_tok_i + 1 < rule.pattern.size() ? &rule.pattern[exp_tok_i + 1] : nullptr));
        if (!result.valid) goto failed;
    }

    // if successful then don't reset the pos
    result.valid = true;
    goto ret;

    failed:
    result.valid = false;

    ret:
    result.size = pos - start_pos;
    pos = start_pos;
    result.statement = rule.statement;

    return result; 
}

ASTNode Parser::convert_match(StmtMatch* match) {
    /* node structure: 
    token label - statement
    children - exprs, sub stmts
    */

    ASTNode node;
    
    
    node.token.label = match->statement;
    node.captures = std::move(match->captures);
    
    for (auto& expr : match->exprs) {
        add_child(node, expr);
    }

    for (auto& stmt : match->sub_stmts) {
        add_child(node, stmt);
    }

    return node;
}

ASTNode Parser::convert_token(Token* token) {
    /* node structure: 
    token label - statement
    children - exprs, sub stmts
    */

    ASTNode node;
    
    node.token = *token;

    return node;
}

std::vector<ASTNode> Parser::run(std::vector<Token>* input) {
    tokens = input;
    pratt_parser.tokens = input;
    pos = 0;
    
    std::vector<ASTNode> output;

    while (!eof(this)){
        StmtMatch match = try_all_statements(grammar_rules);
        output.push_back(std::move(convert_match(&match)));
    }

    if (pos < tokens->size()) {
        utils::error("this is a place the parser shouldn't have got to, even i don't know what you did.", cxt);
    }
    return output;
}

std::vector<Parser::StmtMatch> Parser::get_matches(std::vector<Token>* input,  std::unordered_set<std::string>* start_tokens) {
    tokens = input;
    pratt_parser.tokens = input;
    pos = 0;
    
    std::vector<StmtMatch> output;

    while (!eof(this)){
        if (start_tokens->contains(peek(this).label)) {
            int64_t start_pos = pos;
            StmtMatch match = try_all_statements(grammar_rules, false);
            match.start_pos = start_pos;
            if (match.valid) {
                output.push_back(std::move(match));
                continue;
            }
        }
        pos += 1;
    }

    return output;
}