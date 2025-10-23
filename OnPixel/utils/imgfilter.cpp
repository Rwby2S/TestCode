#include "imgfilter.h"
#include <opencv2/imgproc.hpp>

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

inline double sigmoid(double x, double a, double b)
{
    return 1.0 / (1.0 + cv::exp(-a * (x - b)));
}

cv::Mat AutoLut(const cv::Mat& src, cv::Point offset, cv::Point2f lb, cv::Point2f ub)
{
    // 设置直方图参数
    int histSize = 256; // bin 的数量
    float range[] = { 0, 256 }; // 像素值范围
    const float* histRange = { range };

    // 计算直方图
    cv::Mat hist;
    cv::calcHist(&src, 1, 0, cv::Mat(), hist, 1, &histSize, &histRange);

    // 计算分位数指标
    int p1 = cvRound(src.total() * lb.x);
    int p2 = cvRound(src.total() * ub.x);
    int count = 0, x1 = 256, x2 = 256;
    for (int i = 0; i < 256; i++)
    {
        count += cv::saturate_cast<int>(hist.at<float>(i));
        if (count > p1 && x1 == 256)
            x1 = i;
        if (count > p2)
        {
            x2 = i;
            break;
        }
    }

    x1 = MAX(x1 + offset.x, 0);
    x2 = MIN(x2 + offset.y, 255);
    int y1 = lb.y, y2 = ub.y;
    double a = -(cv::log(255. / y1 - 1) - cv::log(255. / y2 - 1)) / ((x1 - x2) / 255.);
    double b = cv::log(255. / y1 - 1) / a + x1 / 255.0;

    cv::Mat lut(1, 256, CV_8UC1);
    for (int i = 0; i < 256; ++i)
    {
        double corrected = sigmoid(i / 255.0, a, b) * 255.0;
        // 使用 saturate_cast 确保像素值在 [0, 255] 范围内
        lut.at<uchar>(i) = cv::saturate_cast<uchar>(corrected);
    }
    return lut;
}

void AutoLutCorrection(const cv::Mat& src, cv::Mat& dst, cv::Point offset, cv::Point2f lb, cv::Point2f ub)
{
    cv::Mat lut = AutoLut(src, offset, lb, ub);
    cv::LUT(src, lut, dst);
}

cv::Mat singleScaleRetinex(const cv::Mat& image, cv::Mat* enhanced, double sigma)
{
    // 转换为浮点类型并确保输入是单通道或多通道图像
    cv::Mat image64f;
    image.convertTo(image64f, CV_MAKETYPE(CV_32F, image.channels()), 1.0 / 255.0); // 转换为 [0, 1] 范围

    // 高斯模糊
    int k = 6 * cvRound(sigma) + 1;
    cv::Mat blurred;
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

inline void sideWindowMedianFilter(const cv::Mat& src, cv::Mat& dst, int radius, int iteration)
{
    CV_Assert(src.type() == CV_8U); // 只支持单通道灰度图

    int r = radius;
    int src_h = src.rows;
    int src_w = src.cols;

    cv::Mat I;
    src.convertTo(I, CV_64F, 1.0 / 255.0); // 转 double，归一化到 [0,1]

    // padding
    cv::Mat I_padded;
    cv::copyMakeBorder(I, I_padded, r, r, r, r, cv::BORDER_REPLICATE);

    std::vector<cv::Mat> d(8); // 8 个方向结果

    for (int it = 0; it < iteration; it++)
    {
        // 计算 8 个方向的中值结果
        for (int dir = 0; dir < 8; dir++)
        {
            d[dir] = cv::Mat(I_padded.size(), CV_64F);

#pragma omp parallel for collapse(2)
            for (int y = r; y < I_padded.rows - r; y++)
            {
                for (int x = r; x < I_padded.cols - r; x++)
                {
                    std::vector<double> vals;

                    for (int dy = -r; dy <= r; dy++)
                    {
                        for (int dx = -r; dx <= r; dx++)
                        {
                            bool take = false;
                            // Side-window 掩码
                            if (dir == 0 && dx <= 0 && dy <= 0)
                                take = true; // 左上
                            if (dir == 1 && dx <= 0 && dy >= 0)
                                take = true; // 左下
                            if (dir == 2 && dx >= 0 && dy <= 0)
                                take = true; // 右上
                            if (dir == 3 && dx >= 0 && dy >= 0)
                                take = true; // 右下
                            if (dir == 4 && dy <= 0)
                                take = true; // 上
                            if (dir == 5 && dy >= 0)
                                take = true; // 下
                            if (dir == 6 && dx <= 0)
                                take = true; // 左
                            if (dir == 7 && dx >= 0)
                                take = true; // 右

                            if (take)
                            {
                                vals.push_back(I_padded.at<double>(y + dy, x + dx));
                            }
                        }
                    }

                    // 中值
                    std::nth_element(vals.begin(), vals.begin() + vals.size() / 2, vals.end());
                    d[dir].at<double>(y, x) = vals[vals.size() / 2];
                }
            }
        }

        // 更新 I_padded：选择与原始值最接近的方向结果
        cv::Mat I_new = I_padded.clone();

#pragma omp parallel for collapse(2)
        for (int y = r; y < I_padded.rows - r; y++)
        {
            for (int x = r; x < I_padded.cols - r; x++)
            {
                double orig = I_padded.at<double>(y, x);

                double best_val = orig;
                double best_diff = 1e9;

                for (int dir = 0; dir < 8; dir++)
                {
                    double val = d[dir].at<double>(y, x);
                    double diff = std::abs(val - orig);
                    if (diff < best_diff)
                    {
                        best_diff = diff;
                        best_val = val;
                    }
                }

                I_new.at<double>(y, x) = best_val;
            }
        }

        I_padded = I_new;
    }

    // 去掉 padding，写回结果
    cv::Mat I_crop = I_padded(cv::Rect(r, r, src_w, src_h));
    I_crop.convertTo(dst, CV_8U, 255.0);
}
