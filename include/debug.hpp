#pragma once
#include <cstdio>
#include <cstdarg>
#include <string>
#include <fstream>

// Debug系统：支持-g file参数，输出到文件或stderr
class Debug {
private:
    static FILE* output_file_;
    static bool enabled_;
    
public:
    // 初始化debug系统（从main函数的argc/argv解析）
    static void init(int argc, char* argv[]) {
        enabled_ = false;
        output_file_ = nullptr;
        
        for (int i = 1; i < argc; ++i) {
            if (std::string(argv[i]) == "-g" && i + 1 < argc) {
                enabled_ = true;
                std::string filename = argv[i + 1];
                output_file_ = std::fopen(filename.c_str(), "w");
                if (!output_file_) {
                    // 如果无法打开文件，回退到stderr
                    output_file_ = stderr;
                }
                break;
            }
        }
    }
    
    // 清理资源
    static void cleanup() {
        if (output_file_ && output_file_ != stderr) {
            std::fclose(output_file_);
        }
        output_file_ = nullptr;
        enabled_ = false;
    }
    
    // 检查是否启用
    static bool is_enabled() {
        return enabled_;
    }
    
    // printf风格的debug输出
    static void print(const char* format, ...) {
        if (!enabled_) return;
        
        va_list args;
        va_start(args, format);
        
        if (output_file_) {
            std::vfprintf(output_file_, format, args);
            std::fflush(output_file_);
        }
        
        va_end(args);
    }
};

// 全局变量定义
FILE* Debug::output_file_ = nullptr;
bool Debug::enabled_ = false;

// 便捷宏：类似printf的接口
#define DEBUG(...) Debug::print(__VA_ARGS__)
