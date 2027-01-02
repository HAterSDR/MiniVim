/*
Types.hpp
这里放各模块共用的简单类型
注意字符下标和显示列不是一回事,一个Tab在Buffer中只有一个字符,在屏幕上可能占多列.
*/
#ifndef MINIVIM_TYPES_HPP
#define MINIVIM_TYPES_HPP

#include <cstddef>

namespace sjtu {

struct Position {
    //Buffer中的行号和字符下标;插入模式的column_可以等于该行长度
    size_t row_{0};
    size_t column_{0};
};

struct ScreenSize {
    //终端的总行数和总列数,包括底部用于显示命令或提示的那一行
    size_t rows_{0};
    size_t columns_{0};
};

struct Viewport {
    //top_是顶部可见的Buffer行号,left_是左侧可见的显示列
    //rows_和columns_是正文区域的高度和宽度,不包含底部提示行
    size_t top_{0};
    size_t left_{0};
    size_t rows_{1};
    size_t columns_{1};
};


//分别表示普通模式、插入模式和冒号命令行模式
enum class Mode {
    Normal,
    Insert,
    CommandLine,
};

//Basic中支持的四个移动方向,可以由hjkl等按键生成
enum class Motion {
    Left,
    Down,
    Up,
    Right,
};
enum class RangeType {
    CharacterwiseExclusive,
    CharacterwiseInclusive,
    Linewise,
};

enum class RegisterType {
    Characterwise,
    Linewise,
};

enum class OperatorKind {
    Delete,
    Change,
    Yank,
    ShiftLeft,
    ShiftRight,
};

enum class MotionKind {
    Left,           // h
    Backspace,      // <BS>
    Right,          // l
    Down,           // j
    Up,             // k

    LineStart,      // 0
    FirstNonBlank,  // ^
    LineEnd,        // $

    FirstLine,      // gg
    LastLine,       // G

    WordForward,         // w
    WordBackward,        // b
    WordEnd,             // e
    WordEndBackward,     //ge

    BigWordForward,      // W
    BigWordBackward,     // B
    BigWordEnd,          // E
    BigWordEndBackward,  // gE

    MatchPair,      // %
    SearchForward,  // /
    SearchBackward, // ?
    NextMatch,      // n
    PreviousMatch,  // N

    CurrentLine
};

enum class CurswantPolicy {
    Keep,
    Actual,
    EndOfLine,
};

struct MotionSpec {
    //动作种类
    MotionKind kind_{MotionKind::Right};
    std::size_t count_{1};
    bool count_explicit_{false};
};

struct OperatorMotion {
    OperatorKind operator_{OperatorKind::Delete};
    
    std::size_t operator_count_{1};
    bool operator_count_explicit_{false};

    MotionSpec motion_{};

    bool doubled_{false};
};

struct MotionResult {
    //是否成功
    bool success_{false};
    //目标位置
    Position target_{};
    //什么形式的range
    RangeType range_type_{RangeType::CharacterwiseExclusive};
    //期望列的规则如何
    CurswantPolicy curswant_policy_{CurswantPolicy::Actual};
};

struct TextRange {
    Position start_{};
    Position end_{};

    // 保存 motion 原始目标，用于 yank 的光标规则
    Position target_{};

    RangeType type_{RangeType::CharacterwiseExclusive};

    // target 是否在 origin 后面
    bool forward_{true};
    
    bool empty_{false};
};

struct MotionContext {
    // false 表示普通移动；true 表示 operator 后的 motion。
    bool for_operator_{false};

    // 目前用于 cw 特例；其他 operator motion 可以忽略它。
    OperatorKind operator_{OperatorKind::Delete};

    // 垂直移动时保留的目标显示列。
    std::size_t desired_column_{0};
};
} // namespace sjtu

#endif // MINIVIM_TYPES_HPP
