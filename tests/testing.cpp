
#include "lexer.hpp"
#include "utils.hpp"
#include "compiler_cxt.hpp"
#include "parser.hpp"

/*
cd builds/windows/test
ninja
*/

CompilerCxt cxt;

std::string lex_data_file =   "config/C/lex_config.json";
std::string parse_data_file = "config/C/parser_config.json";
std::string pratt_data_file = "config/C/expr_parse_config.json";

int main() {
    Lexer lexer(cxt, lex_data_file);
    Parser parser(cxt, lexer, pratt_data_file, parse_data_file);

    std::vector<Token> lex_output = lexer.run(utils::read_file(utils::get_path("test/test_file.c", cxt), cxt));

    lexer.print_output(lex_output);

    auto parse_output = parser.run(&lex_output);

    ASTPrinter().print(&parse_output);

    return 0;
}