#pragma once
#include <opencv2/core.hpp>

/// <summary>
/// 通过用户选取的点创建插值曲线，用于生成灰阶映射矩阵
/// </summary>
/// <param name="ctrls"></param>
/// <param name="depth"></param> 图像深度 CV_8U
/// <param name="lut"></param> 灰阶映射矩阵
/// <returns></returns>
bool buildLUT(const std::vector<cv::Point2d>& ctrls, int depth, cv::Mat& lut);

// gamma 矫正
void gammaCorrection(const cv::Mat& src, cv::Mat& dst, double gamma);

// 单尺度 retinex 增强
cv::Mat singleScaleRetinex(const cv::Mat& image, cv::Mat* enhanced = nullptr, double sigma = 15);

// 多尺度 retinex 增强
void multiScaleRetinex(const cv::Mat& image, cv::Mat& enhanced, const std::vector<double>& sigmas);

// USM 锐化
void unsharpMask(cv::InputArray src, cv::OutputArray dst, double amount = 0.5, double sigma = 2, double threshold = 0);

// Laplacian 锐化
void laplacianSharpening(cv::InputArray src, cv::OutputArray dst, double amount = 0.5, double threshold = 0);