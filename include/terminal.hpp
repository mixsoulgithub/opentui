#pragma once
#include <iostream>
#include <stdexcept>
#include <string>
#include <termios.h>
#include <tuple>
#include <unistd.h>
#include <vector>
#include <sys/ioctl.h>
#include <cstdint>
#include <sstream>

namespace terminal {

// 颜色结构体：前景色和背景色（每个用int表示RGB，格式：0xRRGGBB）
struct Color {
    int fg;  // 前景色 (0xRRGGBB)
    int bg;  // 背景色 (0xRRGGBB)
    
    constexpr Color(int foreground = 0xFFFFFF, int background = 0x000000)
        : fg(foreground), bg(background) {}
    
    bool operator==(const Color& other) const {
        return fg == other.fg && bg == other.bg;
    }
    
    bool operator!=(const Color& other) const {
        return !(*this == other);
    }
};

// 单元格：存储unicode码点和颜色信息
struct Cell {
    uint32_t codepoint;  // Unicode码点
    Color color;          // 颜色信息
    
    Cell(uint32_t cp = ' ', Color c = Color())
        : codepoint(cp), color(c) {}
};

// UTF-8转换工具函数
namespace detail {
    // 将UTF-8字符串转换为Unicode码点
    inline uint32_t utf8_to_codepoint(const std::string& utf8) {
        if (utf8.empty()) return ' ';//TODO: should return ''? or error?
        unsigned char byte = static_cast<unsigned char>(utf8[0]);
        if ((byte & 0x80) == 0) {
            return byte;  // ASCII
        } else if ((byte & 0xE0) == 0xC0 && utf8.size() >= 2) {
            return ((byte & 0x1F) << 6) | (static_cast<unsigned char>(utf8[1]) & 0x3F);
        } else if ((byte & 0xF0) == 0xE0 && utf8.size() >= 3) {
            return ((byte & 0x0F) << 12) | 
                   ((static_cast<unsigned char>(utf8[1]) & 0x3F) << 6) |
                   (static_cast<unsigned char>(utf8[2]) & 0x3F);
        } else if ((byte & 0xF8) == 0xF0 && utf8.size() >= 4) {
            return ((byte & 0x07) << 18) |
                   ((static_cast<unsigned char>(utf8[1]) & 0x3F) << 12) |
                   ((static_cast<unsigned char>(utf8[2]) & 0x3F) << 6) |
                   (static_cast<unsigned char>(utf8[3]) & 0x3F);
        }
        return ' ';  // 无效UTF-8，返回空格
    }
    
    // 将Unicode码点转换为UTF-8字符串
    inline std::string codepoint_to_utf8(uint32_t cp) {
        if (cp <= 0x7F) {
            return std::string(1, static_cast<char>(cp));
        } else if (cp <= 0x7FF) {
            return std::string(1, static_cast<char>(0xC0 | (cp >> 6))) +
                   std::string(1, static_cast<char>(0x80 | (cp & 0x3F)));
        } else if (cp <= 0xFFFF) {
            return std::string(1, static_cast<char>(0xE0 | (cp >> 12))) +
                   std::string(1, static_cast<char>(0x80 | ((cp >> 6) & 0x3F))) +
                   std::string(1, static_cast<char>(0x80 | (cp & 0x3F)));
        } else {
            return std::string(1, static_cast<char>(0xF0 | (cp >> 18))) +
                   std::string(1, static_cast<char>(0x80 | ((cp >> 12) & 0x3F))) +
                   std::string(1, static_cast<char>(0x80 | ((cp >> 6) & 0x3F))) +
                   std::string(1, static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }
}

// 屏幕类：管理二维字符和颜色数组
class Screen {
private:
    std::vector<std::vector<Cell>> cells_;  // [row][col]
    int rows_;
    int cols_;
    
    // 生成ANSI颜色序列
    static std::string color_sequence(const Color& c) {
        uint8_t fr = (c.fg >> 16) & 0xFF;
        uint8_t fg = (c.fg >> 8) & 0xFF;
        uint8_t fb = c.fg & 0xFF;
        uint8_t br = (c.bg >> 16) & 0xFF;
        uint8_t bg = (c.bg >> 8) & 0xFF;
        uint8_t bb = c.bg & 0xFF;
        
        return "\033[38;2;" + std::to_string(fr) + ";" + 
               std::to_string(fg) + ";" + std::to_string(fb) + 
               ";48;2;" + std::to_string(br) + ";" + 
               std::to_string(bg) + ";" + std::to_string(bb) + "m";
    }

public:
    Screen(int rows, int cols) : rows_(rows), cols_(cols) {
        cells_.resize(rows_, std::vector<Cell>(cols_, Cell(' ', Color())));
    }
    
    // 设置字符和颜色
    void set_char(int row, int col, uint32_t codepoint, Color color = Color()) {
        if (row >= 0 && row < rows_ && col >= 0 && col < cols_) {
            cells_[row][col] = Cell(codepoint, color);
        }
    }
    
    // 设置字符（从UTF-8字符串）
    void set_char(int row, int col, const std::string& utf8, Color color = Color()) {
        set_char(row, col, detail::utf8_to_codepoint(utf8), color);
    }
    
    // 只更新颜色
    void update_color(int row, int col, Color color) {
        if (row >= 0 && row < rows_ && col >= 0 && col < cols_) {
            cells_[row][col].color = color;
        }
    }
    
    // 设置整行字符和颜色
    void set_row(int row, const std::vector<uint32_t>& codepoints, const std::vector<Color>& colors) {
        if (row >= 0 && row < rows_) {
            int max_col = std::min(static_cast<int>(codepoints.size()), cols_);
            for (int col = 0; col < max_col; ++col) {
                cells_[row][col] = Cell(codepoints[col], colors[col]);
            }
        }
    }
    
    // 设置整行字符和颜色（从UTF-8字符串）
    void set_row(int row, const std::vector<std::string>& utf8_chars, const std::vector<Color>& colors) {
        if (row >= 0 && row < rows_) {
            int max_col = std::min(static_cast<int>(utf8_chars.size()), cols_);
            for (int col = 0; col < max_col; ++col) {
                cells_[row][col] = Cell(detail::utf8_to_codepoint(utf8_chars[col]), colors[col]);
            }
        }
    }
    
    // 渲染整个屏幕（支持颜色合并优化）
    void render() const {
        for (int row = 0; row < rows_; ++row) {
            render_row(row, row == rows_ - 1);  // 最后一行不输出换行
        }
        std::cout.flush();
    }
    
    // 渲染单行（支持颜色合并）
    // is_last_row: 如果是最后一行，不输出换行符，避免屏幕底部出现空行
    void render_row(int row, bool is_last_row = false) const {
        if (row < 0 || row >= rows_) return;
        
        std::ostringstream oss;
        Color current_color = Color(0xFFFFFF, 0x000000);  // 默认颜色
        bool color_set = false;
        
        for (int col = 0; col < cols_; ++col) {
            const Cell& cell = cells_[row][col];
            
            // 如果颜色改变，输出新的颜色序列
            if (!color_set || cell.color != current_color) {
                if (color_set) {
                    oss << "\033[0m";  // 重置颜色
                }
                oss << color_sequence(cell.color);
                current_color = cell.color;
                color_set = true;
            }
            
            // 输出字符
            oss << detail::codepoint_to_utf8(cell.codepoint);
        }
        
        // 行尾重置颜色
        if (color_set) {
            oss << "\033[0m";
        }
        
        // 最后一行不输出换行，避免屏幕底部出现空行
        if (is_last_row) {
            std::cout << oss.str();
        } else {
            std::cout << oss.str() << "\r\n";
        }
    }
    
    // 获取尺寸
    int rows() const { return rows_; }
    int cols() const { return cols_; }
};

// 工具函数：将UTF-8字符串解析为码点数组
inline std::vector<uint32_t> parse_utf8(const std::string& str) {
    std::vector<uint32_t> codepoints;
    int i = 0;
    int len = str.size();
    while (i < len) {
        unsigned char byte = static_cast<unsigned char>(str[i]);
        int charLen = 1;
        
        if ((byte & 0x80) == 0) {
            charLen = 1;
        } else if ((byte & 0xE0) == 0xC0) {
            charLen = 2;
        } else if ((byte & 0xF0) == 0xE0) {
            charLen = 3;
        } else if ((byte & 0xF8) == 0xF0) {
            charLen = 4;
        }
        
        if (i + charLen <= len) {
            std::string utf8_char = str.substr(i, charLen);
            uint32_t cp = detail::utf8_to_codepoint(utf8_char);
            codepoints.push_back(cp);
        }
        i += charLen;
    }
    return codepoints;
}

// 其他工具函数
inline void cursor_on() {
    std::cout << "\033[?25h";
    std::cout.flush();
}

inline void cursor_off() {
    std::cout << "\033[?25l";
    std::cout.flush();
}

inline void clear_screen() {
    std::cout << "\033[2J\033[H";
    std::cout.flush();
}

inline std::tuple<int, int> get_winsize() {
    struct winsize w;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == -1) {
        throw std::runtime_error(__FUNCTION__);
    }
    return std::make_tuple(w.ws_col, w.ws_row);
}

inline struct termios original_termios;

inline struct termios config_raw_mode() {
    tcgetattr(STDIN_FILENO, &original_termios);
    
    struct termios raw = original_termios;
    
    raw.c_iflag &= ~(BRKINT | INPCK | ISTRIP | IXON);
    raw.c_oflag &= ~(OPOST);
    raw.c_cflag |= (CS8);
    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
    
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    
    return raw;
}

inline void move_cursor(int down, int right) {
    if (down > 0) {
        std::cout << "\033[" << down << "B";
    } else if (down < 0) {
        std::cout << "\033[" << -down << "A";
    }
    if (right > 0) {
        std::cout << "\033[" << right << "C";
    } else if (right < 0) {
        std::cout << "\033[" << -right << "D";
    }
}

inline void draw_box(int width, int height) {
    std::cout << "┌";
    for (int i = 0; i < width - 2; i++) std::cout << "─";
    std::cout << "┐";
    move_cursor(1, -width);
    for (int i = 0; i < height - 2; i++) {
        std::cout << "│" << std::string(width - 2, ' ') << "│";
        move_cursor(1, -width);
    }
    std::cout << "└";
    for (int i = 0; i < width - 2; i++)
        std::cout << "─";
    std::cout << "┘";
    std::cout.flush();
    move_cursor(-width, -height);
}

} // namespace terminal
