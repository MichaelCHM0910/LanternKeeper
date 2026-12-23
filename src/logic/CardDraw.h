#pragma once
// 升級抽卡：從可選的項目中隨機抽 n 個「不重複」的（不足 n 個就全給）
#include <algorithm>
#include <random>
#include <vector>

template <typename T>
std::vector<T> drawDistinct(std::vector<T> pool, int n, std::mt19937& rng) {
    std::shuffle(pool.begin(), pool.end(), rng);
    if (static_cast<int>(pool.size()) > n) pool.resize(n);
    return pool;
}
