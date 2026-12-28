#include <sstream>
#include <iostream>
#include <array>
#include <algorithm>
#include <functional>
#include <limits>
#include <cmath>
#include <vector>
#include "assistant.hpp"

#include <cstdlib>
#include <cstdio>
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at %d\n", __LINE__); std::exit(1); } } while (0)
#include "test_px_preview.inl"

int main() { testPxPreview(); }
