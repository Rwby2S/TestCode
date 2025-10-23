#pragma once
#include <vector>
#include <opencv2/ximgproc.hpp>

/**
 * @brief  椭圆检测算子, 使用 EdgeDrawing 算法
 * @param  src       输入图片
 * @param  minRadius 半径最小值
 * @param  maxRadius 半径最大值
 * @param  params    EdgeDrawing 算法参数
 * @param  offset    roi 偏移
 * @param  scale     缩放系数
 * @return std::vector<cv::RotatedRect> 椭圆参数列表
 */
std::vector<cv::RotatedRect> findEllipses(
	const cv::Mat& src, float minRadius = 5.0f, float maxRadius = 100.0f,
	const cv::ximgproc::EdgeDrawing::Params& params = cv::ximgproc::EdgeDrawing::Params(),
	cv::Point2f offset = cv::Point(0, 0), float scale = 1.0f);





