// PeakFinder.h
#ifndef PEAKFINDER_H
#define PEAKFINDER_H

#include <vector>
#include <algorithm>

namespace PeakFinder
{
    const float EPS = 2.2204e-16f;

    /*
        Inputs
        x0: input signal        
        extrema: 1 if maxima are desired, -1 if minima are desired
        includeEndpoints - If true the endpoints will be included as possible extrema otherwise they will not be included
        Output
        peakInds: Indices of peaks in x0
    */
    void findPeaks(std::vector<float> x0, std::vector<int>& peakInds, bool includeEndpoints = true, float extrema = 1);
}

inline std::vector<int> findPeaks(const std::vector<double>& data, int spacing = 3, double limit = std::numeric_limits<double>::min(), double prominenceThreshold = 0.01)
{
    int len = data.size();
    if (len == 0)
        return {};

    // 创建一个比 data 大 2*spacing 的新数组 x，并填充 data 两端的 padding
    std::vector<double> x(len + 2 * spacing);
    std::fill(x.begin(), x.begin() + spacing, data[0] - 1e-6); // padding at the beginning
    std::fill(x.end() - spacing, x.end(), data[len - 1] - 1e-6); // padding at the end
    std::copy(data.begin(), data.end(), x.begin() + spacing); // copy the original data into x

    std::vector<bool> peak_candidate(len, true);

    // 对每个 spacing 进行比较
    for (int s = 0; s < spacing; ++s)
    {
        int start_b = spacing - s - 1;
        int start_c = spacing;
        int start_a = spacing + s + 1;

        for (int i = 0; i < len; ++i)
        {
            double h_b = x[start_b + i]; // 候选点之前
            double h_c = x[start_c + i]; // 候选点本身
            double h_a = x[start_a + i]; // 候选点之后
            peak_candidate[i] = peak_candidate[i] && (h_c > h_b) && (h_c > h_a); // 检查局部最大值
        }
    }

    // 获取所有符合 peak_candidate 的索引
    std::vector<int> indices;
    for (int i = 0; i < len; ++i)
    {
        if (peak_candidate[i] && data[i] >= limit)
        {
            indices.push_back(i);
        }
    }

    std::vector<int> filtered;
    for (int peak : indices)
    {
        // 找到左侧和右侧最近的低谷
        double left_min = data[peak];
        double right_min = data[peak];

        // 左侧的最低点
        for (int i = peak - 1; i >= 0; --i)
        {
            if (data[i] < left_min)
            {
                left_min = data[i];
            }
            else if (data[i] > data[peak])
            {
                break; // 如果数据开始上升，跳出
            }
        }

        // 右侧的最低点
        for (int i = peak + 1; i < data.size(); ++i)
        {
            if (data[i] < right_min)
            {
                right_min = data[i];
            }
            else if (data[i] > data[peak])
            {
                break; // 如果数据开始上升，跳出
            }
        }

        // 计算显著性为波峰高度与最近的左右低谷之间的差值
        double prominence = data[peak] - std::max(left_min, right_min);

        // 如果显著性超过阈值，则保留该波峰
        if (prominence >= prominenceThreshold)
        {
            filtered.push_back(peak);
        }
    }

    return filtered;
}

inline std::vector<int> AMPD(const std::vector<double>& data, double prominenceThreshold = 1.5)
{
    int count = data.size();
    std::vector<int> p_data(count, 0); // 用于记录波峰点出现的次数
    std::vector<int> arr_rowsum; // 存储不同窗口大小下局部极值的总和

    // Step 1: 计算不同窗口大小下的局部极值总和
    for (int k = 1; k <= count / 2; ++k)
    {
        int row_sum = 0;
        for (int i = k; i < count - k; ++i)
        {
            if (data[i] > data[i - k] && data[i] > data[i + k])
            {
                row_sum -= 1; // 负数表示极大值点的数量
            }
        }
        arr_rowsum.push_back(row_sum);
    }

    // Step 2: 找到arr_rowsum的最小值索引
    auto min_iter = std::min_element(arr_rowsum.begin(), arr_rowsum.end());
    int min_index = std::distance(arr_rowsum.begin(), min_iter);

    // Step 3: 根据最小索引找到最大窗口大小
    int max_window_length = min_index + 1;

    // Step 4: 找到局部极大值的索引
    for (int k = 1; k <= max_window_length; ++k)
    {
        for (int i = k; i < count - k; ++i)
        {
            if (data[i] > data[i - k] && data[i] > data[i + k])
            {
                p_data[i] += 1;
            }
        }
    }

    // Step 5: 返回那些出现次数等于最大窗口长度的波峰索引
    std::vector<int> peaks;
    for (int i = 0; i < count; ++i)
    {
        if (p_data[i] == max_window_length)
        {
            peaks.push_back(i);
        }
    }

    std::vector<int> filtered;
    for (int peak : peaks)
    {
        // 找到左侧和右侧最近的低谷
        double left_min = data[peak];
        double right_min = data[peak];

        // 左侧的最低点
        for (int i = peak - 1; i >= 0; --i)
        {
            if (data[i] < left_min)
            {
                left_min = data[i];
            }
            else if (data[i] > data[peak])
            {
                break; // 如果数据开始上升，跳出
            }
        }

        // 右侧的最低点
        for (int i = peak + 1; i < data.size(); ++i)
        {
            if (data[i] < right_min)
            {
                right_min = data[i];
            }
            else if (data[i] > data[peak])
            {
                break; // 如果数据开始上升，跳出
            }
        }

        // 计算显著性为波峰高度与最近的左右低谷之间的差值
        double prominence = data[peak] - std::max(left_min, right_min);

        // 如果显著性超过阈值，则保留该波峰
        if (prominence >= prominenceThreshold)
        {
            filtered.push_back(peak);
        }
    }
    return filtered;
}

#endif