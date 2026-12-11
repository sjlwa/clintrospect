#include <iostream>
#include <string>
#include <vector>

namespace {

void print_usage(std::ostream& out) {
    out << "wraio - universal CLI introspection engine\n"
        << "\n"
        << "Usage:\n"
        << "  wraio <command> [options]\n"
        << "\n"
        << "Commands:\n"
        << "  version    Show the WRAIO version\n"
        << "  help       Show this help message\n";
}

} // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);

    if (args.empty()) {
        print_usage(std::cerr);
        return 1;
    }

    const std::string& command = args.front();

    if (command == "version" || command == "--version") {
        std::cout << "wraio 0.1\n";
        return 0;
    }

    if (command == "help" || command == "--help" || command == "-h") {
        print_usage(std::cout);
        return 0;
    }

    std::cerr << "Unknown command: " << command << "\n\n";
    print_usage(std::cerr);
    return 2;
}
