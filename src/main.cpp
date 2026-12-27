#include "cxxopts.hpp"
#include "lexer.hpp"
#include "compiler_cxt.hpp"
#include "utils.hpp"
#include "parser.hpp"
#include "macro_processor.hpp"
#include "semantic_analyzer.hpp"
#include "semantic_ast.hpp"


namespace argparse = cxxopts;

CompilerCxt cxt;

std::string config_files[] = {
    "lex_config.json",
    "parse_config.json",
    "macro_process_config.json",
    "expr_parse_config.json",
    "semantic_config.json"
};

void parse_args(CompilerCxt& cxt, int argc, char **argv) {
    argparse::Options argparser("main", "compiler");

    argparser.add_options()
    ("program", "program file", argparse::value<std::string>())
    ("config", "config folder", argparse::value<std::string>())
    ("o,output", "output file", argparse::value<std::string>())
    ("w,warn", "show warnings", argparse::value<bool>()->default_value("false"))
    ("t,trace", "trace execution", argparse::value<bool>()->default_value("false"))
    ("h,help", "Show help");

    argparser.parse_positional({ "program", "config" });
    
    auto args = argparser.parse(argc, argv);
    
    if (!args.count("program")){
        utils::error("missing program file.", cxt);
    } 

    if (!args.count("config")){
        utils::error("missing config folder.", cxt);
    } 

    if (args.count("help")){
        std::cout << argparser.help() << std::endl;
        exit(0);
    }

    if (args.count("warn")){
        cxt.show_warnings = args["warn"].as<bool>();
    }

    if (args.count("trace")){
        cxt.debug_mode = args["trace"].as<bool>();
    }

    cxt.program_files.push_back(utils::get_path(args["program"].as<std::string>(), cxt).make_preferred());
    cxt.program_file = &cxt.program_files.front();

    cxt.config_folder = utils::get_path(args["config"].as<std::string>(), cxt).make_preferred();

    if (args.count("o")){
        cxt.output_file = utils::get_path(args["o"].as<std::string>(), cxt).make_preferred();
    } else {
        cxt.output_file = cxt.program_files.front();
        cxt.output_file.replace_extension(".asm");
    }

    cxt.current_file = cxt.program_file;
}

int main(int argc, char **argv)
{
    parse_args(cxt, argc, argv);

    for (auto& file : config_files) {
        cxt.config_files.push_back(utils::validate_path(cxt.config_folder / file, cxt));
    }

    Lexer lexer(cxt, cxt.config_folder / "lex_config.json");
    MacroProcessor marco_processor(cxt, lexer, cxt.config_folder / "macro_process_config.json", cxt.config_folder / "expr_parse_config.json");
    Parser parser(cxt, lexer, cxt.config_folder / "parse_config.json", cxt.config_folder / "expr_parse_config.json");
    SemanticAnalyzer semantic_analyzer(cxt.config_folder / "semantic_config.json", cxt.config_folder / "parse_config.json", parser, cxt);

    std::vector<Token> lex_output = lexer.run(utils::read_file(cxt.program_files.front(), cxt));

    if (cxt.debug_mode) {
        lexer.print_output(lex_output);
    }

    lex_output = marco_processor.run(&lex_output);

    if (cxt.debug_mode) {
        lexer.print_output(lex_output, true);
    }

    auto parse_output = parser.run(&lex_output);

    if (cxt.debug_mode) {
        ASTPrinter::print(&parse_output);
    }

    auto semantic_output = semantic_analyzer.run(parse_output);

    if (cxt.debug_mode) {
        SemanticAst::SemanticASTPrinter::print(&semantic_output);
    }

    return 0;
}