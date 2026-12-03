#include <string>
#include <iostream>
#include <fstream>
#include <filesystem>
#include <cstdio>
#include <array>
#include "../includes/ansi_colors.hpp"

using namespace std;

// Cross-platform macros for popen/pclose
#ifdef _WIN32
    #define POPEN _popen
    #define PCLOSE _pclose
#else
    #define POPEN popen
    #define PCLOSE pclose
    #include <sys/wait.h>
#endif

filesystem::path test_compiler_path = filesystem::path("C:/projects/full compiler/build/main/compiler_main.exe").make_preferred();
filesystem::path compiler_config = filesystem::path("C:/projects/full compiler/config/C").make_preferred();

int get_exit_code(int raw_status) {
    if (raw_status == -1) {
        return -1; // Failed to start the shell
    }
#ifdef _WIN32
    return raw_status;
#else
    if (WIFEXITED(raw_status)) {
        return WEXITSTATUS(raw_status);
    }
    return -1;
#endif
}

// Runs a command, captures its stdout + stderr, and returns the exit code
int run_command(string cmd, string& output) {
    output.clear();
    
    // Redirect stderr (2) to stdout (1) so compiler errors are captured too
    cmd += " 2>&1";

#ifdef _WIN32
    // On Windows, cmd.exe needs an outer set of quotes if inner paths are quoted
    cmd = "\"" + cmd + "\"";
#endif

    FILE* pipe = POPEN(cmd.c_str(), "r");
    if (!pipe) {
        return -1;
    }

    array<char, 256> buffer;
    while (fgets(buffer.data(), buffer.size(), pipe) != nullptr) {
        output += buffer.data();
    }

    int raw_status = PCLOSE(pipe);
    return get_exit_code(raw_status);
}

void recurse_and_test(const filesystem::path& folder) {
    for (const auto& entry : filesystem::directory_iterator(folder)) {
        if (entry.is_directory()) {
            cout << ansiColors::green << "|" << entry.path().string() << "|" << ansiColors::reset << endl;
            recurse_and_test(entry.path());
            cout << endl;
        } else if (entry.is_regular_file()) {
            if (entry.path().extension() != ".c") {
                continue;
            }

            cout << ansiColors::yellow << "running: " << entry.path().string() << ansiColors::reset << endl;

            string command = "\"" + test_compiler_path.string() + "\" \"" + entry.path().string() + "\" \"" + compiler_config.string() + "\" -w -t";
            
            string compiler_output;
            int exit_code = run_command(command, compiler_output);

            if (exit_code == 0) {
                cout << ansiColors::green << "success: exit code " << exit_code << ansiColors::reset << endl;
            } else {
                cout << ansiColors::red << "failure: exit code " << exit_code << ansiColors::reset << endl;
            }

            filesystem::path output_path = entry.path();
            output_path.replace_extension(".txt");
            ofstream output_file(output_path.string());
            output_file << compiler_output;
            output_file.close();
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        cout << "invalid arguments" << endl;
        return 1;
    }
    
    filesystem::path test_folder = filesystem::path(argv[1]);

    if (!filesystem::exists(test_folder)) {
        cout << test_folder.string() << " doesn't exist." << endl;
        return 1;
    }

    if (!filesystem::is_directory(test_folder)) {
        cout << test_folder.string() << " isn't a folder." << endl;
        return 1;
    }

    recurse_and_test(test_folder);
    return 0;
}
