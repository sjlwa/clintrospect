#include <iostream>
#include <string>

namespace {

void root_help() {
    std::cout
        << "Usage: helptree [OPTIONS] COMMAND\n"
        << "\n"
        << "A helper CLI for explorer integration tests.\n"
        << "\n"
        << "Commands:\n"
        << "  alpha   Alpha command\n"
        << "  beta    Beta command\n"
        << "\n"
        << "Options:\n"
        << "  -h, --help   Show help\n";
}

void alpha_help() {
    std::cout
        << "Usage: helptree alpha [OPTIONS] [COMMAND]\n"
        << "\n"
        << "Commands:\n"
        << "  nested   Nested command\n"
        << "\n"
        << "Options:\n"
        << "  --alpha-flag   Alpha flag\n";
}

void nested_help() {
    std::cout
        << "Usage: helptree alpha nested [OPTIONS]\n"
        << "\n"
        << "Options:\n"
        << "  --nested-flag   Nested flag\n";
}

void beta_help() {
    std::cout
        << "Usage: helptree beta [OPTIONS]\n"
        << "\n"
        << "Options:\n"
        << "  --beta-flag   Beta flag\n";
}

} // namespace

int main(int argc, char** argv) {
    const std::string first = argc > 1 ? argv[1] : "";

    if (first == "--version" || first == "-V") {
        std::cout << "helptree 9.9.9\n";
        return 0;
    }

    const std::string second =
        argc > 2 && argv[2][0] != '-' ? argv[2] : "";

    if (first == "alpha" && second == "nested") {
        nested_help();
        return 0;
    }

    if (first == "alpha") {
        alpha_help();
        return 0;
    }

    if (first == "beta") {
        beta_help();
        return 0;
    }

    root_help();
    return 0;
}
