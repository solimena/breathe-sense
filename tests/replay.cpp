#include "lab.hpp"
#include <iomanip>
#include <iostream>

extern "C" {
void lab_reset(unsigned);
double* lab_input();
const double* lab_step(unsigned);
}

int main() {
    unsigned seed;
    if (!(std::cin >> seed)) return 1;
    lab_reset(seed);
    unsigned dt;
    std::cout << std::setprecision(17);
    while (std::cin >> dt) {
        auto* input = lab_input();
        for (unsigned i = 0; i < 17; ++i)
            if (!(std::cin >> input[i])) return 2;
        const auto* row = lab_step(dt);
        for (unsigned i = 0; i < bs::labFields; ++i) {
            if (i) std::cout << ' ';
            std::cout << row[i];
        }
        std::cout << '\n';
    }
}
