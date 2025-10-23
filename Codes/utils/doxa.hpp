#pragma once

#include <opencv2/core.hpp>
#include <Doxa/BinarizationFactory.hpp>

Doxa::Image ToDoxaImageReference(const cv::Mat& gsImage)
{
    assert(gsImage.channels() == 1);
    return Doxa::Image::Reference(gsImage.cols, gsImage.rows, (Doxa::Pixel8*)gsImage.data);
}

cv::Mat FromDoxaImage(const Doxa::Image& binaryImage)
{
    return cv::Mat(binaryImage.height, binaryImage.width, CV_8UC1, binaryImage.data);
}