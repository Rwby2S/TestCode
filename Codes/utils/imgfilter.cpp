#include "imgfilter.h"
#include <opencv2/imgproc.hpp>

#include "../../../CORE/AXCore/Utils/Spline.h"

bool buildLUT(const std::vector<cv::Point2d>& ctrls, int depth, cv::Mat& lut)
{
    if (ctrls.size() < 3)
        return false;

    int type = (depth == 8 ? CV_8U : CV_16U);
    uint lutSize = 1 << depth;
    lut.create(1, lutSize, type);

    // 生成曲线
    std::vector<double> ctrlsX, ctrlsY;
    for (int i = 0; i < ctrls.size(); i++) {
        ctrlsX.push_back(ctrls[i].x * (lutSize - 1));
        ctrlsY.push_back(ctrls[i].y * 255.0);
    }

    // 边界导数取 0
    double leftBound = 0, RightBound = 0;
    Geom::Spline sp(ctrlsX.data(), ctrlsY.data(), ctrls.size(), Geom::GivenSecondOrder, leftBound, RightBound);

    if (depth == 8) {
        char* lutPtr = lut.ptr<char>(0);
        for (int i = 0; i < lutSize; i++, lutPtr++) {
            double y = 0;
            if (sp.SinglePointInterp(i, y))
                (*lutPtr) = MIN(255, MAX(0, cvRound(y)));
            else
                return false;
        }
    }
    else {
        short* lutPtr = lut.ptr<short>(0);
        for (int i = 0; i < lutSize; i++, lutPtr++) {
            double y = 0;
            if (sp.SinglePointInterp(i, y))
                (*lutPtr) = MIN(65535, MAX(0, cvRound(y)));
            else
                return false;
        }
    }

    return true;
}

void gammaCorrection(const cv::Mat& src, cv::Mat& dst, double gamma)
{
    // 像素值范围归一化到 [0, 1]
    src.convertTo(dst, CV_32F, 1.0 / 255.0);

    // 应用伽马校正
    cv::pow(dst, gamma, dst);

    // 将像素值范围还原到 [0, 255]
    dst *= 255;
    dst.convertTo(dst, CV_8U);
}

cv::Mat singleScaleRetinex(const cv::Mat& image, cv::Mat* enhanced, double sigma)
{
    // 转换为浮点类型并确保输入是单通道或多通道图像
    cv::Mat image64f;
    image.convertTo(image64f, CV_MAKETYPE(CV_32F, image.channels()), 1.0 / 255.0); // 转换为 [0, 1] 范围

    // 高斯模糊
    int k = 6 * cvRound(sigma) + 1;
    cv::Mat blurred;
    // cv::stackBlur(image64f, blurred, cv::Size(k, k));
    cv::GaussianBlur(image64f, blurred, cv::Size(k, k), 0, 0);

    // 避免 log(0) 溢出，提升模糊结果并计算 log(I) - log(L)
    cv::Mat I, L;
    cv::log(image64f + cv::Scalar::all(1e-2), I); // 加 0.1 避免 log(0)
    cv::log(blurred + cv::Scalar::all(1e-2), L); // 加 0.1 避免 log(0)
    cv::Mat retinex = I - L;

    if (enhanced)
    {
        // 归一化到 0 ~ 255
        cv::Mat normalized;
        cv::normalize(retinex, normalized, 0, 255, cv::NORM_MINMAX);
        normalized.convertTo(*enhanced, CV_MAKETYPE(CV_8U, image.channels())); // 转换为 8-bit 图像
    }

    return retinex;
}

void multiScaleRetinex(const cv::Mat& image, cv::Mat& enhanced, const std::vector<double>& sigmas)
{
    cv::Mat retinex = cv::Mat::zeros(image.size(), CV_MAKETYPE(CV_32F, image.channels()));
    for (double sigma : sigmas)
        retinex += singleScaleRetinex(image, nullptr, sigma);

    retinex /= cv::saturate_cast<double>(sigmas.size());

    // 归一化到 0 ~ 255
    cv::Mat normalized;
    cv::normalize(retinex, normalized, 0, 255, cv::NORM_MINMAX);
    normalized.convertTo(enhanced, CV_MAKETYPE(CV_8U, image.channels())); // 转换为 8-bit 图像
}

void unsharpMask(cv::InputArray src, cv::OutputArray dst, double amount, double sigma, double threshold)
{
    cv::Mat src_ = src.getMat();

    // Step 1: Create the blurred image (using Gaussian blur)
    cv::Mat blurred;
    cv::GaussianBlur(src_, blurred, cv::Size(0, 0), sigma);

    // Step 2: Calculate the difference (the "residual" or "detail")
    cv::Mat detail = src_ - blurred;

    // Step 3: Enhance the details by adding the difference back to the original image
    cv::Mat sharpened;
    cv::addWeighted(src_, 1 + amount, detail, -amount, 0, sharpened);

    // Step 4: Apply thresholding if needed (optional)
    cv::threshold(sharpened, sharpened, threshold, 0, cv::THRESH_TOZERO);

    dst.assign(sharpened);
}

void laplacianSharpening(cv::InputArray src, cv::OutputArray dst, double amount, double threshold)
{
    cv::Mat src_ = src.getMat();

    // Step 1: Compute the Laplacian of the image
    cv::Mat laplacian;
    cv::Laplacian(src_, laplacian, -1); // 3x3 kernel for Laplacian

    // Step 2: Add the Laplacian to the original image (to sharpen it)
    cv::Mat sharpened;

    cv::addWeighted(src_, 1 + amount, laplacian, -amount, 0, sharpened);

    // Step 3: Apply thresholding if needed (optional)
    cv::threshold(sharpened, sharpened, threshold, 0, cv::THRESH_TOZERO);

    dst.assign(sharpened);
}
