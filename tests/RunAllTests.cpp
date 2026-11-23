#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

static std::string quote(const std::string& value) {
#ifdef _WIN32
    return "\"" + value + "\"";
#else
    std::string result = "'";
    for (char c : value) result += c == '\'' ? "'\\''" : std::string(1, c);
    return result + "'";
#endif
}

int main() {
    std::filesystem::current_path(VENGINE_TEST_DIRECTORY);
    const std::string command = quote(VENGINE_CTEST_COMMAND) + " --output-on-failure";
    if (std::system(command.c_str()) != 0) {
        std::cerr << "Regression tests failed.\n";
        return 1;
    }
    return 0;
}
