#include "pratt_parser.hpp"
#include "utils.hpp"
#include "lexer.hpp"
#include "json.hpp"

using json = nlohmann::json;

bool PrattParser::has(uint32_t mask, TypeMask t) {
    return mask & (uint32_t)t;
}

std::pair<PrattParser::Rule*, ErrorInfo> PrattParser::find_rule(const Token& t) {
    auto it = by_id.find(t.id);
    if (it == by_id.end()) {
        return {nullptr, {"unknown token rule: '" + t.label + "'", t.loc}};
    }
    return {it->second, {"", t.loc}};
}

bool PrattParser::valid_expr(PrattParser::ExprResult& expr) {
    return expr.error.message.empty();
}

PrattParser::PrattParser(
    CompilerCxt& cxt, 
    int64_t& pos, 
    Lexer& lex, 
    std::filesystem::path file) : cxt(cxt), pos(pos), lexer(lex), json_validator(cxt, json_schema) {
        if (!std::filesystem::exists(file)) return;
        auto old_file = cxt.current_file;
        cxt.current_file = &file;

        auto pratt_config = load_and_validate_json<ordered_json>(cxt, file, json_validator);
        load_json(pratt_config);
        cxt.current_file = old_file;    
}

void PrattParser::load_json(ordered_json& data) {
    rules.clear();
    by_id.clear();
    by_label.clear();

    rules.reserve(data.size());

    for (auto& [key, value] : data.at("expr definitions").items()) {
        Rule rule;

        Lexer::Rule* lex_rule = lexer.find_lex_rule(key);
        
        if (!lex_rule) {
            utils::error("unknown lexer rule: " + key, cxt);
        } else {
            rule.id = lex_rule->id;
            rule.label = lex_rule->label;
        }

        // types → bitmask
        if (!value.contains("types")) {
            utils::error("rule missing types: " + key, cxt);
        }

        for (auto& type : value["types"]) {
            if (auto it = type_map.find(type); it != type_map.end())
                rule.type_mask |= it->second;
        }

        // precedence
        if (has(rule.type_mask, Infix) || has(rule.type_mask, Ternary)) {
            if (value.contains("lbp") && value.contains("rbp")) {
                rule.lbp = value["lbp"];
                rule.rbp = value["rbp"];
            } else if (value.contains("precedence") && value.contains("associativity")) {
                uint16_t p = value["precedence"];
                std::string assoc = value.value("associativity", "left");

                rule.lbp = (assoc == "right") ? p + 1 : p;
                rule.rbp = (assoc == "right") ? p : p + 1;
            } else {
                utils::error("infix missing precedence or associativity: " + key, cxt);
            }

        }

        if (has(rule.type_mask, Prefix) && value.contains("prefix bp")) {
            rule.rbp = value["prefix bp"];
        }
        if (has(rule.type_mask, Postfix) && value.contains("postfix bp")) {
            rule.lbp = value["postfix bp"];
        }

        if (has(rule.type_mask, OpeningWrapper)) {
            if (!value.contains("matching wrapper")) {
                utils::error(rule.label + " expression definition missing the matching closing wrapper: ", cxt);
            }
            for (int i = 0; i < rules.size(); i++) {
                auto& r = rules[i];
                if (r.label == value["matching wrapper"].get<std::string>()) {
                    if (!has(r.type_mask, ClosingWrapper)) {
                        utils::error("the expression '" + rule.label + "' matching closing wrapper '" + r.label + "' isn't defined as a closing wrapper.", cxt);
                    }
                    rule.matching_wrapper = i;
                    r.matching_wrapper = rules.size();
                    break;
                }
            }
            if (rule.matching_wrapper < 0 || rule.matching_wrapper >= rules.size()) {
                utils::error(ErrorInfo{"the '" + rule.label + "' expressions matching closing wrapper '" + value["matching wrapper"].get<std::string>() + "' wasn't found.",
                    .context = {ErrorInfo{"try putting the closing wrappers before the opening wrappers in the expression definition list"}}}, cxt);
            }
        }

        rules.push_back(rule);
    }

    // rebuild lookup tables
    for (auto& r : rules) {
        by_id[r.id] = &r;
        by_label[r.label] = &r;
    }
}

PrattParser::ExprResult PrattParser::parse_atom() {
    Token tok = consume(this);
    auto rule_pair = find_rule(tok);
    Rule* rule = rule_pair.first;

    if (!rule) {
        return {.error = rule_pair.second};
    }


    if (has(rule->type_mask, Value)) {
        return {ASTNode(tok)};
    }

    if (has(rule->type_mask, Prefix)) {
        ASTNode node(tok);

        ExprResult right = parse_expr(rule->rbp);

        if (!valid_expr(right)) {
            return right;
        }

        node.children.push_back(
            std::make_unique<ASTNode>(std::move(right.node))
        );

        return {std::move(node)};
    }

    if (has(rule->type_mask, OpeningWrapper)) {
        ExprResult expr = parse_expr(0);
        
        if (!valid_expr(expr)) return expr;

        if (eof(this)) {
            return {.error = {"expected closing wrapper but the file ended", tokens->back().loc}};
        }

        auto closing_wrapper_pair = find_rule(consume(this));
        if (!closing_wrapper_pair.first) {return {.error = closing_wrapper_pair.second};}
        auto closing_wrapper = closing_wrapper_pair.first;

        if (!has(closing_wrapper->type_mask, ClosingWrapper) || closing_wrapper != &rules[rule->matching_wrapper]) {
            return {.error = {"expected a '" + rules[rule->matching_wrapper].label + "'", closing_wrapper_pair.second.loc}};
        }

        return expr;
    }

    
    return {.error = {"unexpected token '" + tok.label + "' while parsing an expression", tok.loc}};
}

 PrattParser::ExprResult PrattParser::parse_expr(uint16_t rbp) {
    if (eof(this)) return {};
    ExprResult left_expr = parse_atom();

    if (!valid_expr(left_expr)) return left_expr;
    ASTNode& left = left_expr.node;

    while (!eof(this)) {
        Token& tok = peek(this);
        auto rule_pair = find_rule(tok);
        Rule* rule = rule_pair.first;

        if (!rule) {
            ExprResult res = {.error = rule_pair.second};
            res.error.context = {ErrorInfo{"did you forget to terminate the expression?", tok.loc}};
            return res;
        };
        if (has(rule->type_mask, ExprTerminator)) {
            return {std::move(left)};
        }

        // function calls such as foo(a) and foo() might be incorrectly classified as wrapper_contents instead of func_call.
        if (has(rule->type_mask, OpeningWrapper)) {
            bool is_call = has(rule->type_mask, FuncCall);
            left.token.label = is_call ? "func_call" : "wrapper_contents";

            consume(this);

            if (eof(this)) {
                return {.error = {std::string("unclosed ") + 
                    (is_call ? "function call" : "wrapper") + 
                    " '" + rule->label + "'", tokens->back().loc}};
            }
            
            std::pair<Rule*, ErrorInfo> next_pair;
            Rule* next;
            bool got_sep = false;

            goto start;
            while (true) {
                if (eof(this)) {
                    return {.error = {"unclosed wrapper '" + rule->label + "'", tokens->back().loc}};
                }

                next_pair = find_rule(peek(this));
                next = next_pair.first;
                if (!next) return {.error = next_pair.second};

                if (has(next->type_mask, ClosingWrapper)) {
                    if (got_sep) {
                        return {.error = {"expected a '" + rule->label + "' after the separator but got a '" + next->label + "'", tokens->back().loc}};
                    }
                    if (next != &rules[rule->matching_wrapper]) {
                        return {.error = {"expected a '" + rules[rule->matching_wrapper].label + "' but got a '" + next->label + "'", next_pair.second.loc}};
                    }
                    consume(this);
                    break;
                }

                next_pair = find_rule(peek(this));
                next = next_pair.first;
                if (!next) return {.error = next_pair.second};

                // comma / separator
                if (has(next->type_mask, ArgSep)) {
                    consume(this);
                    got_sep = true;
                } else {
                    return {.error = {"invalid function argument separator", next_pair.second.loc}};
                }

                start:
                if (eof(this)) {
                    return {.error = {"unclosed wrapper '" + rule->label + "'", tokens->back().loc}};
                }

                next_pair = find_rule(peek(this));
                next = next_pair.first;
                if (!next) return {.error = next_pair.second};

                if (has(next->type_mask, ClosingWrapper)) {
                    if (next != &rules[rule->matching_wrapper]) {
                        return {.error = {"expected a '" + rules[rule->matching_wrapper].label + "' but got a '" + next->label + "'", next_pair.second.loc}};
                    }
                    if (got_sep) {
                        return {.error = {"expected a '" + rule->label + "' after the separator but got a '" + next->label + "'", tokens->back().loc}};
                    }

                    consume(this);
                    break;
                }

                ExprResult arg_expr = parse_expr(0);

                if (!valid_expr(arg_expr)) {
                    if (is_call) {
                        arg_expr.error.context = {ErrorInfo{"expected a function argument but got an invalid expression", peek(this).loc}};
                    } else {
                        arg_expr.error.context = {ErrorInfo{"expected a wrapper content but got an invalid expression", peek(this).loc}};
                    }
                    return arg_expr;
                };

                ASTNode& arg = arg_expr.node;

                add_child(left, arg);

                got_sep = false;
            }
            continue;
        }

        if (has(rule->type_mask, Ternary)  && rule->lbp > rbp) {
            consume(this);  // "?", cond op

            ASTNode node;

            node.token = tok;

            add_child(node, left);  

            ExprResult true_stmt_expr = parse_expr(0);

            if (!valid_expr(true_stmt_expr)) return true_stmt_expr;
            ASTNode& true_stmt = true_stmt_expr.node;

            add_child(node, true_stmt);

            if (eof(this)) {
                return {.error = {"expected a ternary separator but the file ended.", tokens->back().loc}};
            }

            Token stmt_sep = consume(this);

            auto seperator_pair = find_rule(stmt_sep);
            if (!seperator_pair.first) return {.error = {"expected ternary separator, got '" + stmt_sep.label + "'.", stmt_sep.loc}};

            if (!has(seperator_pair.first->type_mask, TernarySeperator)) {
                return {.error = {"expected ternary separator, got '" + stmt_sep.label + "'.", stmt_sep.loc}};
            }
            
            ExprResult false_stmt_expr = parse_expr(0);

            if (!valid_expr(false_stmt_expr)) return false_stmt_expr;
            ASTNode& false_stmt = false_stmt_expr.node;

            add_child(node, false_stmt);

            left = std::move(node);
                
            continue;
        }
        
        if (!has(rule->type_mask, Postfix) && (!has(rule->type_mask, Infix) || rule->lbp <= rbp)) break;

        Token op = consume(this);

        ASTNode node;
        node.token = op;

        if (has(rule->type_mask, Postfix)){
            add_child(left, node);
            continue;
        }
        add_child(node, left);

        left = std::move(node);


        
        ExprResult right_expr = parse_expr(rule->rbp);

        if (!valid_expr(right_expr)) return right_expr;
        ASTNode& right = right_expr.node;

        add_child(left, right);
    }

    return {std::move(left)};
}