#include "conv3d.cuh"
#include <vector>
#include <opencv2/core.hpp>

__global__ void conv3d_with_impulse_kernel(const float* input, float* output, int width, int height, int layers, const float* kernel, int rows, int cols)
{
    // 当前线程的体素位置
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    int z = blockIdx.z * blockDim.z + threadIdx.z;

    if (x >= width || y >= height || z >= layers)
        return;

    // 计算半径
    int rows2 = rows / 2;
    int cols2 = cols / 2;

    float val = 0.0f;
    for (int ky = -rows2; ky <= rows2; ++ky)
    {
        for (int kx = -cols2; kx <= cols2; ++kx)
        {
            int sx = MIN(MAX(x + kx, 0), width - 1);
            int sy = MIN(MAX(y + ky, 0), height - 1);
            int idx = z * width * height + sy * width + sx;
            int kIdx = (ky + rows2) * cols + (kx + cols2);

            val += input[idx] * kernel[kIdx];
        }
    }

    float valT = 0.0f;
    for (int ky = -cols2; ky <= cols2; ++ky)
    {
        for (int kx = -rows2; kx <= rows2; ++kx)
        {
            int sx = MIN(MAX(x + kx, 0), width - 1);
            int sy = MIN(MAX(y + ky, 0), height - 1);
            int idx = z * width * height + sy * width + sx;
            int kIdx = (kx + rows2) * cols + (ky + cols2);

            valT += input[idx] * kernel[kIdx];
        }
    }

    int idx = z * width * height + y * width + x;
    output[idx] = fmaxf(val, valT);
}

std::vector<float> getKernel(int ksize = 15, int radius = 3, float amount = 3.)
{
    CV_Assert(ksize % 2 == 1 && radius > 0 && 2 * radius + 1 <= ksize);

    std::vector<float> data(ksize, 0.0f);
    int center = ksize / 2;

    for (int i = -radius; i <= radius; ++i)
        data[center + i] = amount - abs(i);

    float sigma = radius * 2.f;
    for (int i = -radius; i <= radius; ++i)
    {
        float x = static_cast<float>(i);
        float factor = std::exp(-(x * x) / (2 * sigma * sigma));
        data[center + i] *= factor;
    }

    float sum = 0.f;
    for (float& v : data)
        sum += v;

    float mean = sum / ksize;
    for (float& v : data)
        v -= mean;

    return data;
}

void ConvolveWithCUDA(const float* src, float* dst, int width, int height, int layers, KernelParams params)
{
    size_t total = width * height * layers;
    size_t bytes = total * sizeof(float);

    // 分配显存
    float *d_input = nullptr, *d_output = nullptr;
    cudaMalloc(reinterpret_cast<void**>(&d_input), bytes);
    cudaMalloc(reinterpret_cast<void**>(&d_output), bytes);

    std::vector<float> parameters = getKernel(params.ksize, params.radius, params.amount);
    std::vector<float> weights(params.width, 1.0f);
    weights[params.width / 2] = 0.f;

    cv::Mat impulse(1, params.ksize, CV_32F, parameters.data());
    cv::Mat fuse(params.width, 1, CV_32F, weights.data());
    cv::Mat kernel = fuse * impulse;
    float* ptr = reinterpret_cast<float*>(kernel.data);

    float* d_kernel = nullptr;
    size_t bytes2 = params.ksize * params.width * sizeof(float);
    cudaMalloc(reinterpret_cast<void**>(&d_kernel), bytes2);

    // 拷贝数据
    cudaMemcpy(d_input, src, bytes, cudaMemcpyHostToDevice);
    cudaMemcpy(d_kernel, ptr, bytes2, cudaMemcpyHostToDevice);

    dim3 threads(16, 16, 1); // 每层二维图像平面
    dim3 blocks((width + 15) / 16, (height + 15) / 16, layers);

    conv3d_with_impulse_kernel<<<blocks, threads>>>(
        d_input, d_output, width, height, layers, d_kernel, kernel.rows, kernel.cols);

    cudaDeviceSynchronize();

    // 拷贝结果
    cudaMemcpy(dst, d_output, bytes, cudaMemcpyDeviceToHost);

    // 清理
    cudaFree(d_input);
    cudaFree(d_output);
    cudaFree(d_kernel);
}