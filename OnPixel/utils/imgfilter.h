#pragma once
#include <opencv2/core.hpp>

// gamma 矫正
void gammaCorrection(const cv::Mat& src, cv::Mat& dst, double gamma);

// 自动灰阶拉伸
cv::Mat AutoLut(const cv::Mat& src, cv::Point offset = cv::Point(0, -120), cv::Point2f lb = cv::Point2f(0.1f, 10), cv::Point2f ub = cv::Point2f(0.9f, 246));

// 自动灰阶拉伸
void AutoLutCorrection(const cv::Mat& src, cv::Mat& dst, cv::Point offset = cv::Point(-20, 20), cv::Point2f lb = cv::Point2f(0.1f, 10), cv::Point2f ub = cv::Point2f(0.9f, 246));

// 单尺度 retinex 增强
cv::Mat singleScaleRetinex(const cv::Mat& image, cv::Mat* enhanced = nullptr, double sigma = 15);

// 多尺度 retinex 增强
void multiScaleRetinex(const cv::Mat& image, cv::Mat& enhanced, const std::vector<double>& sigmas);

// USM 锐化
void unsharpMask(cv::InputArray src, cv::OutputArray dst, double amount = 0.5, double sigma = 2, double threshold = 0);

// Laplacian 锐化
void laplacianSharpening(cv::InputArray src, cv::OutputArray dst, double amount = 0.5, double threshold = 0);

// 侧窗中值滤波
void sideWindowMedianFilter(const cv::Mat& src, cv::Mat& dst, int radius, int iteration = 1);

