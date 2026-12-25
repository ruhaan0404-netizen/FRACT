#include "stats.h"

#include <gtest/gtest.h>
#include <cmath>
#include <vector>

using namespace fract::stats;

TEST(StatsTest, MedianBasic) {
    EXPECT_DOUBLE_EQ(median({42.0}), 42.0);
    EXPECT_DOUBLE_EQ(median({9.0, 1.0, 5.0}), 5.0);
    EXPECT_DOUBLE_EQ(median({10.0, 2.0, 4.0, 8.0}), 6.0);
}

TEST(StatsTest, IQRBasic) {
    // Sorted: [1, 2, 3, 4, 5], n=5 -> Q1 at pos 1.0 = 2.0, Q3 at pos 3.0 = 4.0 -> IQR = 2.0
    EXPECT_DOUBLE_EQ(iqr({5.0, 1.0, 4.0, 2.0, 3.0}), 2.0);
    EXPECT_DOUBLE_EQ(iqr({7.0}), 0.0);
}

TEST(StatsTest, MannWhitneyTextbookExample) {
    // Group A = [1, 2, 3, 4], Group B = [5, 6, 7, 8] -> complete separation: U1=0, U2=16
    auto res = mann_whitney_u({1.0, 2.0, 3.0, 4.0}, {5.0, 6.0, 7.0, 8.0});
    EXPECT_DOUBLE_EQ(res.u1, 0.0);
    EXPECT_DOUBLE_EQ(res.u2, 16.0);
    // mu = 8, sigma = sqrt(16 * 9 / 12) = sqrt(12) = 3.4641016, z = -8 / sqrt(12) = -2.309401
    EXPECT_NEAR(res.z, -8.0 / std::sqrt(12.0), 1e-6);
    EXPECT_NEAR(res.p_value, 0.0209213, 1e-5);
}

TEST(StatsTest, MannWhitneyTies) {
    std::vector<double> a = {1.0, 2.0, 2.0, 3.0};
    std::vector<double> b = {2.0, 3.0, 4.0, 5.0};
    auto res = mann_whitney_u(a, b);
    // Combined sorted: 1(A), 2(A), 2(A), 2(B), 3(A), 3(B), 4(B), 5(B)
    // Ranks: 1->1; 2s->(2+3+4)/3=3; 3s->(5+6)/2=5.5; 4->7; 5->8
    // R1 = 1 + 3 + 3 + 5.5 = 12.5; U1 = 12.5 - 10 = 2.5; U2 = 16 - 2.5 = 13.5
    EXPECT_DOUBLE_EQ(res.u1, 2.5);
    EXPECT_DOUBLE_EQ(res.u2, 13.5);
    EXPECT_GT(res.p_value, 0.0);
    EXPECT_LT(res.p_value, 0.25);
}

TEST(StatsTest, MannWhitneyIdenticalSamples) {
    auto res = mann_whitney_u({5.0, 5.0, 5.0, 5.0}, {5.0, 5.0, 5.0, 5.0});
    EXPECT_FALSE(std::isnan(res.p_value));
    EXPECT_DOUBLE_EQ(res.p_value, 1.0);
    EXPECT_DOUBLE_EQ(res.z, 0.0);

    auto same_dist = mann_whitney_u({1.0, 2.0, 3.0, 4.0}, {1.0, 2.0, 3.0, 4.0});
    EXPECT_DOUBLE_EQ(same_dist.u1, same_dist.u2);
    EXPECT_DOUBLE_EQ(same_dist.p_value, 1.0);
}

TEST(StatsTest, VarghaDelaneyA12) {
    EXPECT_DOUBLE_EQ(vargha_delaney_a12({10.0, 11.0, 12.0}, {1.0, 2.0, 3.0}), 1.0);
    EXPECT_DOUBLE_EQ(vargha_delaney_a12({1.0, 2.0, 3.0}, {10.0, 11.0, 12.0}), 0.0);
    EXPECT_DOUBLE_EQ(vargha_delaney_a12({1.0, 2.0, 3.0}, {1.0, 2.0, 3.0}), 0.5);

    std::vector<double> a = {1.0, 2.0, 2.0, 4.0};
    std::vector<double> b = {2.0, 3.0, 3.0, 5.0};
    double a12_ab = vargha_delaney_a12(a, b);
    double a12_ba = vargha_delaney_a12(b, a);
    EXPECT_NEAR(a12_ab + a12_ba, 1.0, 1e-12);
    EXPECT_LT(a12_ab, 0.5);
}

TEST(StatsTest, BootstrapMedianCI) {
    auto ci1 = bootstrap_median_ci({1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 2000, 0.05, 42);
    auto ci2 = bootstrap_median_ci({1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 2000, 0.05, 42);
    EXPECT_DOUBLE_EQ(ci1.low, ci2.low);
    EXPECT_DOUBLE_EQ(ci1.high, ci2.high);
    EXPECT_DOUBLE_EQ(ci1.estimate, 4.0);
    EXPECT_LE(ci1.low, ci1.estimate);
    EXPECT_GE(ci1.high, ci1.estimate);

    auto noisy = bootstrap_median_ci({1.0, 2.0, 50.0, 100.0, 200.0}, 2000, 0.05, 42);
    auto tight = bootstrap_median_ci({5.0, 5.0, 5.0, 5.0, 5.0}, 2000, 0.05, 42);
    EXPECT_GT(noisy.high - noisy.low, tight.high - tight.low);
    EXPECT_DOUBLE_EQ(tight.low, 5.0);
    EXPECT_DOUBLE_EQ(tight.high, 5.0);
}
