#include <cstdlib>
#include <iostream>
#include <string_view>

int main(int argc, char* argv[])
{
    const bool help = argc == 2 && std::string_view(argv[1]) == "--help";
    auto& output = help ? std::cout : std::cerr;
    output << "Использование: mycpu --units=N <точка монтирования>\n";
    return help ? EXIT_SUCCESS : EXIT_FAILURE;
}
