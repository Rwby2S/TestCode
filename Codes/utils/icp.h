#pragma once
#include <opencv2/core.hpp>
#include <vector>

typedef struct
{
    cv::Matx22f R;
    cv::Point2f T;
    std::vector<double> distances;
    int iter;
} IcpReporter;

IcpReporter icp(const cv::Mat& canvas, const std::vector<cv::Point2f>& src, const std::vector<cv::Point2f>& dst, int max_iterations = 30, double eps = 1e-3);
