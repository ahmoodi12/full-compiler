#include <string>
#include <iostream>
#include "../includes/ansi_colors.hpp"
#include <filesystem>

using namespace std;

// .make_preferred() converts '/' to '\' on Windows automatically
filesystem::path test_compiler_path = filesystem::path("C:/projects/full compiler/build/main/compiler_main.exe").make_preferred();
filesystem::path compiler_config = filesystem::path("C:/projects/full compiler/config/C").make_preferred();

int get_exit_code(int raw_status) {
    if (raw_status == -1) {
        return -1; // Failed to start the shell
    }
#ifdef _WIN32
    // Windows returns the process exit code directly
    return raw_status;
#else
    // Linux/macOS pack the exit code inside a status bitmask
    if (WIFEXITED(raw_status)) {
        return WEXITSTATUS(raw_status);
    }
    return -1; // Process crashed or was killed by a signal
#endif
}

void recurse_and_test(const filesystem::path& folder) {
    // Use directory_iterator (not recursive) since you recurse manually below
    for (const auto& entry : filesystem::directory_iterator(folder)) {
        if (entry.is_directory()) {
            cout << ansiColors::green << "| " << entry.path().string() << " |" << ansiColors::reset << endl;
            recurse_and_test(entry.path());
            cout << endl;
        } else if (entry.is_regular_file()) {
            if (entry.path().extension() != ".c") {
                continue; // Skip non-C files
            }
            cout << ansiColors::yellow << "running: " << entry.path().string() << ansiColors::reset << endl;
            
            // Wrap BOTH paths in quotes because of the space in "full compiler"
            string command = "\"" + test_compiler_path.string() + "\" \"" + 
            entry.path().string() + "\" \"" + compiler_config.string() + "\" -w";
            
            // On Windows, cmd.exe needs an extra outer set of quotes if multiple paths are quoted
            #ifdef _WIN32
            command = "\"" + command + "\"";
            #endif

            int exit_code = get_exit_code(system(command.c_str()));
            if (exit_code == 0) {
                cout << ansiColors::green << "success: exit code " << exit_code << ansiColors::reset << endl;
            } else {
                cout << ansiColors::red << "failure: exit code " << exit_code << ansiColors::reset << endl;
            }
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