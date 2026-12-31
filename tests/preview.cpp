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
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed at %s:%d (%s)\n", __FILE__, __LINE__, #expr); std::exit(1); } } while (0)
#ifdef _WIN32
#include <chrono>
#include "player_px_state.hpp"
#include "test_px_state.inl"
#ifdef MK_PX_LIVE
#include "player_px_live.hpp"
#include "test_px_live.inl"
#include "test_px2.inl"
#endif
#endif
#include "test_px_preview.inl"

int main() { testPxPreview(); }
