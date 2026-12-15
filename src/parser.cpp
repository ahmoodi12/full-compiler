#include "parser.hpp"
#include "json_validator.hpp"
#include "lexer.hpp"
#include "utils.hpp"

Parser::Rule* Parser::find_rule(std::string stmt) {
    for (auto& rule : grammar_rules) {
        if (rule.statement == stmt) {
            return &rule;
        }
    }
    return nullptr;
}

Parser::TokenRule Parser::make_token_base(Lexer& lexer, std::string token) {
    Parser::TokenRule token_base;
    Lexer::Rule* lex_rule = lexer.find_lex_rule(token);
    if (lex_rule) {
        token_base.id = lex_rule->id;
        token_base.label = lex_rule->label;
    } else {
        token_base.label = token;
    }
    token_base.is_variable_statement(this);
    return token_base;
}

void Parser::add_seq_tokens(ordered_json& sequence, Parser::Rule& rule) {
    for (auto& token : sequence) {
        if (token.is_object()) {
            for (auto& [capture_label, capture_token] : token.items()) {
                TokenRule token_rule = make_token_base(lexer, capture_token);
                token_rule.capture_name = capture_label;
                
                rule.pattern.push_back(std::move(token_rule));
            }
        } else {
            rule.pattern.push_back(std::move(make_token_base(lexer, token)));
        }
    }
}

void Parser::parse_grammar_rule(
    ordered_json& pattern,
    const std::string& statement_str,
    std::vector<Parser::Rule>& rules, 
    int seq_i = 0) {
    int rule_i = rules.size() - 1;
        
    for (; seq_i < pattern.size(); seq_i++) {
        ordered_json& sequence = pattern[seq_i];
        Rule& rule = rules[rule_i];

        if (sequence.is_array()) {
            add_seq_tokens(sequence, rule);
        } else if (sequence.contains("repeat")) {
            TokenRule token_rule = make_token_base(lexer, sequence.at("repeat"));
            token_rule.repeat = 1;
            if (sequence.contains("separator")) {
                token_rule.separator = std::make_unique<TokenRule>(make_token_base(lexer, sequence.at("separator")));
            }

            rule.pattern.push_back(std::move(token_rule));

        } else {
            Rule optional_path;

            optional_path.statement = statement_str;

            for (auto& token : rule.pattern) {
                optional_path.pattern.emplace_back(token.copy());
            }
            
            add_seq_tokens(pattern[seq_i].at("optional"), optional_path);
            
            optional_path.parent_i = rule_i;
            
            rules.push_back(std::move(optional_path));

            parse_grammar_rule(pattern, statement_str, rules, seq_i + 1);
        }
    }
}


void Parser::parse_grammar_rules(
    ordered_json& grammar,
    std::vector<Parser::Rule>& rules) {

    for (auto& [statement_str, value] : grammar.items()) {
        Rule rule{statement_str};
        
        auto& pattern = value.at("pattern");
        if (pattern.empty()) {
            utils::error("the statement rule '" + rule.statement + "' can't have a empty pattern.", cxt);
        }

        if (pattern[0].is_object()) {
            utils::error("the statement rule '" + rule.statement + " patterns first token can't be optional (assumed to be the keyword).", cxt);
        }

        rules.push_back(std::move(rule));

        parse_grammar_rule(pattern, statement_str, rules);

    }
}

Parser::Parser(
        CompilerCxt& Cxt, 
        Lexer& lex,
        std::filesystem::path file,
        std::filesystem::path pratt_file) 
        : cxt(Cxt), pratt_parser(Cxt, pos, lex, pratt_file), json_validator(Cxt, json_schema), lexer(lex) {
    
    if (file.empty()) return;
    ordered_json data = load_and_validate_json<ordered_json>(cxt, file, json_validator);
    
    auto old = cxt.current_file;
    cxt.current_file = &file;

    ordered_json grammar = data.at("grammar");

    parse_grammar_rules(utils::json_get<ordered_json>(grammar, "variables", cxt), variable_sub_statements);

    parse_grammar_rules(utils::json_get<ordered_json>(grammar, "statements", cxt), grammar_rules);

    if (pratt_file.empty()) {
        pratt_parser.load_json(data);
    } else {
        ordered_json pratt_data = load_and_validate_json<ordered_json>(cxt, pratt_file, pratt_parser.json_validator);
        pratt_parser.load_json(pratt_data);
    }
    cxt.current_file = old;
}

void Parser::load_json(ordered_json data) {
    
    ordered_json grammar = data.at("grammar");

    parse_grammar_rules(utils::json_get<ordered_json>(grammar, "variables", cxt), variable_sub_statements);

    parse_grammar_rules(utils::json_get<ordered_json>(grammar, "statements", cxt), grammar_rules);
    
    if (data.contains("expr definitions")) {
        pratt_parser.load_json(data.at("expr definitions"));
    }
}

void Parser::repeat(StmtMatch& result, TokenRule& repeat_token, bool use_separator, TokenRule* stop_token, TokenRule* separator_token) {
    result.valid = false;
    bool got_separator = false;
    goto start;
    while (!eof(this)) {   
        if (use_separator) {
            if (eof(this)) {
                result.error.message = "expected a '" + separator_token->label + "' or '" + stop_token->label + "' but the file ended.";
                result.error.loc = tokens->back().loc;
                return;
            }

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
            
            auto& token = peek(this);
            if (!separator_token->label.empty() && token.label != separator_token->label) {
                result.error.message = "expected a '" + separator_token->label + "' or '" + stop_token->label + "' but got a '" + token.label + "'";
                result.error.loc = token.loc;
            } else {           
                consume(this);
                got_separator = true;
            }
        }
        
        start:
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
            utils::error(longest_match.error, cxt, false, true);
        }
        return std::move(longest_match);
    }
    return {};
}

void Parser::match_token(StmtMatch& result, TokenRule& exp_token, Token& token) {
    if (exp_token.label == "__expr__") {
        PrattParser::ExprResult expr = pratt_parser.parse_expr(0);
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
        if (!exp_token.var){
            result.error.message = "unknown token '" + exp_token.label + "' from expected pattern."; 
            result.error.loc = token.loc;
            goto failed;
        }

        StmtMatch match = match_stmt(*exp_token.var);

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

        match_token(result, exp_token, token);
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

std::vector<ASTNode> Parser::get_matches(std::vector<Token>* input,  std::unordered_set<std::string>* start_tokens) {
    tokens = input;
    pratt_parser.tokens = input;
    pos = 0;
    
    std::vector<ASTNode> output;

    while (!eof(this)){
        if (start_tokens->contains(peek(this).label)) {
            int64_t start_pos = pos;
            StmtMatch match = try_all_statements(grammar_rules, false);
            match.start_pos = start_pos;
            if (match.valid) {
                output.push_back(std::move(convert_match(&match)));
                continue;
            }
        }
        pos += 1;
    }

    return output;
}