#include "dsp/datalink_ldpc.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace styxmtr::dsp::datalink {

namespace {

// clang-format off
// The tables are the definition of the codes: both stations need the same, so never
// change them once the mode is on the air.
constexpr std::array<std::uint16_t, 150> kLong1_2 = { // 12 groups of 8, 18 of 3
    958, 2372, 3399, 3438, 3717, 4186, 5059, 6291,
    1765, 2306, 3335, 3784, 5172, 5591, 6764, 8090,
    203, 1293, 3077, 3486, 4093, 5304, 5865, 6217,
    1118, 1261, 5679, 6174, 6299, 6390, 7162, 7870,
    262, 1144, 1626, 3198, 5617, 7633, 7790, 7990,
    1152, 1154, 3149, 4531, 4558, 4916, 5567, 6405,
    1765, 2243, 2793, 5277, 5449, 6455, 6848, 7726,
    1075, 1081, 2730, 3133, 6101, 6111, 6452, 7908,
    2733, 3429, 3979, 4040, 4512, 4656, 6427, 6536,
    1043, 2877, 2927, 5895, 6051, 6524, 6744, 6862,
    1264, 1678, 2855, 3062, 3638, 5470, 7546, 7710,
    1319, 1742, 2594, 4405, 5565, 5771, 7914, 7990,
    186, 851, 1265,
    3198, 5853, 6510,
    206, 796, 7272,
    559, 1058, 1351,
    2878, 4197, 5584,
    293, 1029, 5609,
    2331, 2647, 4730,
    1633, 4252, 4937,
    1833, 4872, 7356,
    6104, 6253, 6985,
    1578, 2241, 5374,
    780, 3729, 7519,
    893, 4647, 5170,
    292, 3007, 5941,
    1901, 3788, 5522,
    1739, 1755, 2514,
    3688, 4637, 7775,
    4876, 4916, 5450,
};
constexpr std::array<std::uint16_t, 160> kLong2_3 = { // 4 groups of 13, 36 of 3
    281, 378, 796, 1027, 2929, 2940, 3699, 4064, 4103, 4250, 4431, 4715, 5292,
    134, 2282, 2447, 2510, 2645, 3117, 3193, 3621, 4308, 4469, 4806, 4972, 5138,
    440, 871, 1442, 1715, 1846, 2323, 2725, 3417, 3536, 4379, 4688, 4774, 4793,
    229, 585, 740, 784, 957, 1081, 1526, 1691, 1699, 2203, 3113, 3850, 4978,
    3456, 4568, 5247,
    1842, 2074, 3844,
    2000, 2492, 2735,
    125, 3649, 4748,
    296, 2511, 4917,
    3413, 3703, 4761,
    1838, 2687, 4355,
    319, 2294, 2624,
    1742, 2506, 2590,
    1231, 2373, 2932,
    555, 863, 3427,
    908, 2574, 5232,
    141, 1497, 2542,
    1686, 1929, 4324,
    2330, 3396, 4880,
    738, 4885, 5339,
    971, 2206, 3343,
    2618, 4213, 5042,
    37, 368, 3079,
    492, 4756, 4949,
    1075, 1234, 5365,
    861, 1070, 2940,
    2824, 3607, 5051,
    1950, 3054, 4304,
    1235, 3242, 4919,
    753, 3989, 4172,
    1797, 2163, 2741,
    245, 1540, 1826,
    1936, 5028, 5298,
    4267, 4438, 5255,
    201, 434, 2510,
    116, 599, 727,
    1769, 1797, 1833,
    632, 666, 4888,
    1340, 1711, 3182,
    3644, 5303, 5325,
};
constexpr std::array<std::uint16_t, 180> kLong3_4 = { // 5 groups of 12, 40 of 3
    85, 504, 544, 810, 1058, 1557, 1627, 1832, 2036, 3043, 3665, 3959,
    20, 1095, 1257, 1915, 2494, 2621, 2706, 3393, 3399, 3481, 3553, 3728,
    299, 868, 1000, 1092, 1877, 2676, 2753, 3116, 3348, 3586, 3589, 3847,
    359, 530, 857, 1068, 1116, 1195, 1965, 2047, 2266, 3169, 3714, 3883,
    52, 582, 1245, 1596, 2101, 2168, 2435, 2522, 2808, 2816, 3279, 3824,
    1559, 1868, 3660,
    69, 583, 2267,
    146, 2256, 3740,
    760, 3882, 4039,
    258, 2182, 2626,
    2187, 2564, 2783,
    666, 2497, 2610,
    1337, 2635, 3256,
    864, 1693, 3679,
    708, 2690, 3161,
    1225, 2451, 3825,
    1107, 1670, 3286,
    364, 2234, 3307,
    843, 1703, 3943,
    2507, 3714, 4046,
    1075, 1578, 3474,
    1452, 3606, 3913,
    545, 1696, 3994,
    1298, 1931, 3412,
    239, 1322, 2805,
    873, 1762, 3182,
    656, 2038, 3387,
    1460, 1666, 2378,
    135, 2204, 2800,
    351, 2059, 3489,
    3379, 3728, 3768,
    1500, 2556, 3343,
    477, 3639, 3770,
    3482, 3599, 3730,
    2986, 3041, 3982,
    578, 1422, 3456,
    1451, 3197, 3693,
    1574, 3745, 3832,
    2638, 3391, 3770,
    2454, 2640, 3004,
    555, 957, 1029,
    1000, 1169, 3531,
    1211, 3812, 3983,
    1897, 2599, 3988,
    3151, 3228, 3875,
};
constexpr std::array<std::uint16_t, 150> kShort1_2 = { // 12 groups of 8, 18 of 3
    208, 452, 669, 678, 747, 826, 1009, 1251,
    355, 476, 665, 754, 1032, 1121, 1364, 1610,
    53, 243, 617, 696, 823, 1074, 1185, 1237,
    34, 232, 301, 640, 1139, 1508, 1530, 1608,
    216, 234, 628, 914, 917, 969, 1122, 1289,
    346, 443, 553, 1055, 1106, 1315, 1372, 1550,
    213, 218, 542, 621, 1219, 1227, 1291, 1567,
    559, 672, 780, 795, 911, 950, 1286, 1300,
    183, 585, 587, 1192, 1221, 1313, 1334, 1363,
    242, 359, 516, 871, 1134, 1150, 1578, 1615,
    37, 161, 237, 245, 646, 720, 909, 1354,
    556, 758, 997, 1018, 1150, 1291, 1427, 1462,
    418, 1131, 1525,
    86, 1214, 1265,
    139, 170, 353,
    48, 694, 1589,
    465, 843, 1584,
    732, 902, 1329,
    941, 1388, 1483,
    216, 567, 690,
    237, 1089, 1303,
    124, 668, 1034,
    262, 1318, 1398,
    965, 1022, 1547,
    196, 991, 1443,
    204, 535, 769,
    1050, 1070, 1117,
    596, 702, 1450,
    143, 756, 1109,
    261, 1511, 1605,
};
constexpr std::array<std::uint16_t, 160> kShort2_3 = { // 4 groups of 13, 36 of 3
    41, 78, 156, 207, 580, 589, 739, 804, 823, 850, 891, 955, 1052,
    34, 442, 487, 510, 525, 633, 637, 721, 868, 889, 966, 992, 1038,
    126, 205, 244, 434, 693, 743, 795, 868, 919, 982, 1000, 1051, 1056,
    88, 94, 269, 273, 301, 337, 366, 591, 652, 850, 855, 963, 1025,
    344, 496, 1077,
    162, 198, 1027,
    99, 680, 961,
    815, 1014, 1067,
    60, 171, 222,
    43, 188, 865,
    53, 109, 618,
    37, 890, 1052,
    164, 746, 779,
    236, 293, 527,
    662, 996, 1071,
    623, 790, 929,
    392, 441, 737,
    180, 774, 945,
    75, 146, 738,
    359, 684, 808,
    144, 783, 885,
    119, 371, 535,
    448, 578, 642,
    517, 921, 1069,
    12, 974, 1010,
    166, 467, 833,
    56, 150, 360,
    207, 533, 989,
    298, 994, 1045,
    171, 403, 762,
    0, 836, 912,
    395, 981, 1044,
    519, 817, 1066,
    166, 668, 725,
    259, 420, 950,
    493, 883, 1037,
    55, 401, 751,
    364, 658, 1028,
    669, 734, 827,
    252, 376, 742,
};
constexpr std::array<std::uint16_t, 180> kShort3_4 = { // 5 groups of 12, 40 of 3
    25, 99, 109, 150, 218, 312, 322, 362, 416, 613, 725, 794,
    16, 68, 132, 259, 352, 411, 524, 534, 588, 656, 695, 715,
    14, 42, 106, 142, 159, 212, 348, 370, 561, 570, 604, 808,
    0, 123, 209, 278, 319, 332, 441, 446, 560, 579, 646, 763,
    31, 207, 230, 238, 292, 310, 453, 581, 591, 668, 707, 765,
    317, 750, 778,
    16, 657, 800,
    369, 666, 731,
    153, 217, 539,
    218, 739, 760,
    212, 618, 716,
    278, 710, 792,
    31, 69, 389,
    112, 336, 424,
    163, 705, 775,
    189, 672, 793,
    35, 244, 675,
    106, 201, 670,
    146, 262, 284,
    303, 488, 782,
    171, 642, 798,
    464, 668, 808,
    19, 541, 770,
    266, 585, 789,
    392, 565, 577,
    123, 184, 541,
    231, 337, 730,
    8, 119, 165,
    455, 553, 567,
    56, 422, 789,
    478, 754, 797,
    410, 420, 631,
    132, 636, 809,
    400, 536, 774,
    228, 368, 562,
    59, 125, 568,
    204, 274, 516,
    62, 115, 555,
    307, 533, 626,
    316, 447, 483,
    53, 511, 576,
    154, 204, 206,
    423, 460, 763,
    80, 497, 742,
    44, 360, 762,
};
// clang-format on

constexpr float kLlrMax = 30.0F;

// log(1 + exp(-x)) for x >= 0, from a table.
class Correction {
public:
    Correction() {
        for (std::size_t i = 0; i < table_.size(); ++i) {
            table_[i] = float(std::log1p(std::exp(-(double(i) + 0.5) / kStepsPerUnit)));
        }
    }
    float operator()(float x) const {
        const auto i = std::size_t(x * float(kStepsPerUnit));
        return i < table_.size() ? table_[i] : 0.0F;
    }

private:
    static constexpr int kStepsPerUnit = 32;
    std::array<float, 9 * kStepsPerUnit> table_{};
};

const Correction& correction() {
    static const Correction c;
    return c;
}

// What two bits say about their sum.
float boxPlus(float a, float b, const Correction& f) {
    const float size = std::min(std::abs(a), std::abs(b));
    return ((a < 0.0F) != (b < 0.0F) ? -size : size) + f(std::abs(a + b)) - f(std::abs(a - b));
}

} // namespace

Code::Code(int n, int k, const std::uint16_t* table, int highGroups, int highDegree) : n_(n), k_(k) {
    const int m = n - k;
    const int z = n / 60;
    const int q = m / z;
    const int groups = k / z;
    const int edges = highGroups * highDegree + (groups - highGroups) * 3;
    perCheck_ = edges / q;
    bits_.resize(std::size_t(m) * std::size_t(perCheck_));
    std::vector<int> filled(std::size_t(m), 0);
    for (int g = 0; g < groups; ++g) {
        const int degree = g < highGroups ? highDegree : 3;
        for (int e = 0; e < degree; ++e, ++table) {
            for (int bit = 0; bit < z; ++bit) {
                const int check = (int(*table) + bit * q) % m;
                const int at = check * perCheck_ + filled[std::size_t(check)]++;
                bits_[std::size_t(at)] = std::uint16_t(g * z + bit);
            }
        }
    }
}

const Code& Code::get(Rate rate, bool shortBlock) {
    static const std::array<Code, 6> codes = {
        Code(16'200, 8'100, kLong1_2.data(), 12, 8),  Code(16'200, 10'800, kLong2_3.data(), 4, 13),
        Code(16'200, 12'150, kLong3_4.data(), 5, 12), Code(3'240, 1'620, kShort1_2.data(), 12, 8),
        Code(3'240, 2'160, kShort2_3.data(), 4, 13),  Code(3'240, 2'430, kShort3_4.data(), 5, 12)};
    return codes[std::size_t(rate) + (shortBlock ? 3U : 0U)];
}

Code::Bits Code::encode(const Bits& data) const {
    Bits out(data.begin(), data.begin() + k_);
    out.reserve(std::size_t(n_));
    std::uint8_t parity = 0;
    for (std::size_t at = 0; at < bits_.size(); at += std::size_t(perCheck_)) {
        for (std::size_t i = at; i < at + std::size_t(perCheck_); ++i) {
            parity ^= data[bits_[i]];
        }
        out.push_back(parity);
    }
    return out;
}

bool Code::settled(const FVec& llr) const {
    bool before = false;
    for (std::size_t check = 0; check < std::size_t(n_ - k_); ++check) {
        const bool parity = llr[std::size_t(k_) + check] < 0.0F;
        bool odd = parity != before;
        for (std::size_t i = 0; i < std::size_t(perCheck_); ++i) {
            odd ^= llr[bits_[check * std::size_t(perCheck_) + i]] < 0.0F;
        }
        if (odd) {
            return false;
        }
        before = parity;
    }
    return true;
}

// Sum-product, one check after the other with the newest values. The parity bits form
// a chain through the checks, so that this converges in about half the rounds.
bool Code::decode(FVec& llr, int maxRounds) const {
    const Correction& f = correction();
    const int m = n_ - k_;
    const int degree = perCheck_ + 2; // at most 14, at rate 3/4
    std::array<float, 16> in{};
    std::array<float, 16> left{};
    std::array<std::size_t, 16> at{};
    FVec messages(std::size_t(m) * std::size_t(degree), 0.0F);
    for (float& v : llr) {
        v = std::clamp(v, -kLlrMax, kLlrMax);
    }
    for (int round = 0; round < maxRounds; ++round) {
        bool holds = true;
        for (int check = 0; check < m; ++check) {
            const std::uint16_t* bits = &bits_[std::size_t(check) * std::size_t(perCheck_)];
            float* message = &messages[std::size_t(check) * std::size_t(degree)];
            const int d = check == 0 ? degree - 1 : degree; // the first check has one parity bit
            bool odd = false;
            for (int i = 0; i < d; ++i) {
                const auto u = std::size_t(i);
                at[u] = i < perCheck_ ? std::size_t(bits[i]) : std::size_t(k_ + check - (i - perCheck_));
                odd ^= llr[at[u]] < 0.0F;
                in[u] = llr[at[u]] - message[i];
            }
            holds = holds && !odd;
            // For every bit what all the others say.
            left[0] = in[0];
            for (int i = 1; i < d - 1; ++i) {
                left[std::size_t(i)] = boxPlus(left[std::size_t(i - 1)], in[std::size_t(i)], f);
            }
            float right = in[std::size_t(d - 1)];
            message[d - 1] = left[std::size_t(d - 2)];
            for (int i = d - 2; i > 0; --i) {
                message[i] = boxPlus(left[std::size_t(i - 1)], right, f);
                right = boxPlus(right, in[std::size_t(i)], f);
            }
            message[0] = right;
            for (int i = 0; i < d; ++i) {
                llr[at[std::size_t(i)]] = in[std::size_t(i)] + message[i];
            }
        }
        // The values changed on the way, so look again at how they stand now.
        if (holds && settled(llr)) {
            return true;
        }
    }
    return false;
}

} // namespace styxmtr::dsp::datalink
