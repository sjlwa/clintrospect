#include <algorithm>
#include <cstddef>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    const std::string stream = argc > 1 ? argv[1] : "out";
    const std::size_t count = argc > 2 ? std::stoul(argv[2]) : 1024;

    const std::string chunk(256, 'x');

    auto write_to = [&](std::ostream& os) {
        std::size_t remaining = count;

        while (remaining > 0) {
            const std::size_t n = std::min(remaining, chunk.size());
            os.write(chunk.data(), static_cast<std::streamsize>(n));
            remaining -= n;
        }
    };

    if (stream == "out" || stream == "both")
        write_to(std::cout);

    if (stream == "err" || stream == "both")
        write_to(std::cerr);

    return 0;
}
