#pragma once

#include <cuda_runtime.h>
#include <device_launch_parameters.h>

__global__ void conv3d_with_impulse_kernel(
    const float* input,
    float* output,
    int width,
    int height,
    int layers,
    const float* kernel,
    int rows,
    int cols);


struct KernelParams
{
    int ksize = 15;
    int width = 3;
    int radius = 2;
    float amount = 3.0f;
};


extern "C" void ConvolveWithCUDA(
    const float* src,
    float* dst,
    int width,
    int height,
    int layers,
    KernelParams params);
