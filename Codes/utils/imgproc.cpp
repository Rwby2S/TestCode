#include "imgproc.hpp"

std::vector<cv::RotatedRect> findEllipses(
	const cv::Mat& src, float minRadius, float maxRadius,
	const cv::ximgproc::EdgeDrawing::Params& params,
	cv::Point2f offset, float scale)
{
	cv::Mat resized;
	// 进行图片缩放
	if (std::abs(scale - 1.0) < DBL_EPSILON)
		resized = src;
	else
		cv::resize(src, resized, cv::Size(), scale, scale, cv::INTER_AREA);
	// 创建边缘检测算子
	auto ed = cv::ximgproc::createEdgeDrawing();
	ed->setParams(params);
	// 边缘检测
	ed->detectEdges(resized);
	// 椭圆检测
	std::vector<cv::Vec6d> ellipses;
	ed->detectEllipses(ellipses);

	// 筛选想要的椭圆
	std::vector<cv::RotatedRect> output;
	for (auto& ell : ellipses)
	{
		cv::RotatedRect elp;
		// 椭圆中心
		elp.center.x = static_cast<float>(ell[0]) / scale + offset.x;
		elp.center.y = static_cast<float>(ell[1]) / scale + offset.y;
		// 椭圆长短轴
		elp.size.width = 2.0f * static_cast<float>(ell[2] + ell[3]) / scale;
		elp.size.height = 2.0f * static_cast<float>(ell[2] + ell[4]) / scale;
		// 椭圆偏转角度
		elp.angle = static_cast<float>(ell[5]);
		// 根据轴长进行筛选1
		if (MIN(elp.size.width, elp.size.height) >= 2 * minRadius &&
			MAX(elp.size.width, elp.size.height) <= 2 * maxRadius)
			output.push_back(elp);
	}

	return output;
}
