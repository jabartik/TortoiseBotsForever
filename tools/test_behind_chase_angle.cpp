#include "../ai/playerbot/ReachChaseAngle.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

namespace
{
    constexpr float pi = 3.14159265358979323846f;
    constexpr float degree = pi / 180.0f;
    constexpr float epsilon = 1e-5f;

    float Separation(float first, float second)
    {
        return std::abs(std::remainder(first - second, 2.0f * pi));
    }
}

int main()
{
    for (float facing : {0.0f, 90.0f * degree, 180.0f * degree, 270.0f * degree})
    {
        for (std::size_t count = 1; count <= 5; ++count)
        {
            std::array<float, 5> spots{};
            float const spacing = count > 1 ? 100.0f * degree / static_cast<float>(count - 1) : 0.0f;
            for (std::size_t index = 0; index < count; ++index)
            {
                float const angle = ai::BehindChaseAngle(index, count);
                CHECK(angle >= 0.0f && angle < 2.0f * pi);
                spots[index] = std::fmod(facing + angle, 2.0f * pi);
                CHECK(std::cos(spots[index] - facing) < 0.0f);
                CHECK(Separation(spots[index], facing + pi) <= 50.0f * degree + epsilon);
                if (count == 1)
                    CHECK(Separation(spots[index], facing + pi) < epsilon);
                if (index > 0)
                    CHECK(std::abs(Separation(spots[index], spots[index - 1]) - spacing) < epsilon);
                for (std::size_t other = 0; other < index; ++other)
                    CHECK(Separation(spots[index], spots[other]) + epsilon >= spacing);
            }
        }
    }

    float const angle = ai::BehindChaseAngle(2, 4);
    float const first = std::fmod(150.0f * degree + angle, 2.0f * pi);
    float const turned = std::fmod(175.0f * degree + angle, 2.0f * pi);
    CHECK(turned < first);
    CHECK(std::abs(std::remainder(turned - first, 2.0f * pi) - 25.0f * degree) < epsilon);
    std::cout << "Behind chase angle tests passed\n";
}
