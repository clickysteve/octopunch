// As much of a test framework as this needs.
#pragma once
#include <JuceHeader.h>
#include <iostream>
inline int failures = 0, checks = 0;
#define CHECK(x) do { ++checks; if (! (x)) { ++failures; std::cout << "FAILED " << __FILE__ << ":" << __LINE__ << "  " #x "\n"; } } while (false)
#define NEAR(a, b, by) do { ++checks; const double a_ = (double) (a), b_ = (double) (b); if (! (std::abs (a_ - b_) <= (by))) { ++failures; std::cout << "FAILED " << __FILE__ << ":" << __LINE__ << "  " #a " is " << a_ << ", wanted " << b_ << "\n"; } } while (false)
struct Test { const char* name; std::function<void()> run; };
inline void runAll (const std::vector<Test>& tests, const juce::String& only = {})
{
    for (const auto& t : tests) if (only.isEmpty() || only == t.name) { const int f = failures; t.run(); std::cout << (failures == f ? "ok      " : "BROKEN  ") << t.name << std::endl; }
    std::cout << checks << " checks, " << failures << " failed\n";
}
