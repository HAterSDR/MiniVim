#include "Command.hpp"

namespace sjtu {


EditorAction NormalModeParser::Feed(KeyEvent key) {
    //根据传入的key生成Action,在Basic部分中你应该直接调用GenerateMotion
    //注意清空当前状态
    //注意一万个边界
    //注意把pending放在开头判断
    if (key.code_ == KeyCode::Escape) {
        ResetState();
        return {};
    }
    switch(state_){
        case ParserState::Normal:
            return FeedNormal(key);

        case ParserState::PendingG:
            return FeedPendingG(key);

        case ParserState::PendingOperator:
            return FeedPendingOperator(key);

        case ParserState::PendingOperatorG:
            return FeedPendingOperatorG(key);
    }
    ResetState();
    return {};
        /*if(pending_){
            if(pending_.value()=='g'){
            switch(value){
                case 'g':{
                    auto action = GenerateCommand(ActionKind::JumpToLineStart,pending_count == 0 ? 1 : pending_count);
                    ResetState();
                    return action;
                }
                default:break;
            }
        }
            if(pending_.value() == 'd'){
                
            }
        }
        
        if(value>='0' && value<='9'){
            size_t digit = value - '0';
            if(digit == 0 && pending_count == 0){
                auto action = GenerateCommand(ActionKind::JumpToColStart);
                ResetState();
                return action;
            }
            else{
                pending_count = pending_count*10 + digit;
                count = pending_count;
                if(digit == 0) return {};
            }
        };
        switch (value) {
            case 'h':{
                auto action = GenerateMotion(Motion::Left,count);
                ResetState();
                return action;
            }
            case 'j':{
                auto action = GenerateMotion(Motion::Down,count);
                ResetState();
                return action;
            }
            case 'k':{
                auto action = GenerateMotion(Motion::Up,count);
                ResetState();
                return action;
            }
            case 'l':{
                auto action = GenerateMotion(Motion::Right,count);
                ResetState();
                return action;
            }
            case 'i':{
                auto action = GenerateCommand(ActionKind::InsertBefore,count);
                ResetState();
                return action;
            }
            case 'I':{
                auto action = GenerateCommand(ActionKind::InsertStart,count);
                ResetState();
                return action;
            }
            case 'a':{
                auto action = GenerateCommand(ActionKind::InsertAfter,count);
                ResetState();
                return action;
            }
            case 'A':{
                auto action = GenerateCommand(ActionKind::InsertLast,count);
                ResetState();
                return action;
            }
            case 'o':{
                auto action = GenerateCommand(ActionKind::OpenNext,count);
                ResetState();
                return action;
            }
            case 'O':{
                auto action = GenerateCommand(ActionKind::OpenPrev,count);
                ResetState();
                return action;
            }
            case ':':{
                auto action = GenerateCommand(ActionKind::EnterCommandLine);
                ResetState();
                return action;
            }
            case 'x':{
                auto action = GenerateCommand(ActionKind::Delete,count);
                ResetState();
                return action;
            }
            case 'X':{
                auto action = GenerateCommand(ActionKind::DeleteBefore,count);
                ResetState();
                return action;
            }
            case 'G':{
                auto action = GenerateCommand(ActionKind::JumpToLineEnd,pending_count);
                ResetState();
                return action;
            }
            case 'g':state_ = ParserState::PendingG;break;
            case '0':{
                auto action = GenerateCommand(ActionKind::JumpToColStart,pending_count);
                ResetState();
                return action;
            }
            case '$':{
                auto action = GenerateCommand(ActionKind::JumpToColEnd,pending_count);
                ResetState();
                return action;
            }
            case '^':{
                auto action = GenerateCommand(ActionKind::JumpToRealStart);
                ResetState();
                return action;
            };
            case 'd':{
                pending_ = 'd';
            }
            //TODO: 今天得完成i, I, a, A, o, O,r;
            //力竭了只做了前六个
        default:
            break;
        }
        return {};
    }

    //switch (key.code_) {
    //case KeyCode::ArrowLeft:
        //return GenerateMotion(Motion::Left);
    //case KeyCode::ArrowRight:
        //return GenerateMotion(Motion::Right);
    //case KeyCode::ArrowUp:
        //return GenerateMotion(Motion::Up);
    //case KeyCode::ArrowDown:
        //return GenerateMotion(Motion::Down);
    //default:
        //return {};
    //}
    //虽然不要求这些按键,但是我们给你的Terminal.hpp可以处理这些你键盘上的特殊按键并把他们放在了keycode里
    //在Vim中,它们对应着hjkl.
        */
    
    
}
EditorAction NormalModeParser::FeedNormal(KeyEvent key){
    if (key.code_ == KeyCode::Backspace) {
        return MakeNormalMotion(MotionKind::Backspace);
    }

    if (key.code_ != KeyCode::Character) {
        ResetState();
        return {};
    }

    const char value = key.value_;
    if (value >= '0' && value <= '9') {
        const std::size_t digit =
            static_cast<std::size_t>(value - '0');

        if (digit == 0 && !prefix_count_explicit_) {
            return MakeNormalMotion(MotionKind::LineStart);
        }
        ConsumePrefixDigit(digit);
        return {};
    }
    switch(value){
         case 'h':{
            return MakeNormalMotion(MotionKind::Left);
        }
        case 'j':{
            return MakeNormalMotion(MotionKind::Down);
        }
        case 'k':{                
            return MakeNormalMotion(MotionKind::Up);
        }
        case 'l':{
            return MakeNormalMotion(MotionKind::Right);
        }
        case 'i':{
            auto action = GenerateCommand(ActionKind::InsertBefore,prefix_count_);
            ResetState();
            return action;
        }
        case 'I':{
            auto action = GenerateCommand(ActionKind::InsertStart,prefix_count_);
            ResetState();
            return action;
        }
        case 'a':{
            auto action = GenerateCommand(ActionKind::InsertAfter,prefix_count_);
            ResetState();
            return action;
        }
            case 'A':{
            auto action = GenerateCommand(ActionKind::InsertLast,prefix_count_);
            ResetState();
            return action;
        }
        case 'o':{
            auto action = GenerateCommand(ActionKind::OpenNext,prefix_count_);
            ResetState();
            return action;
        }
        case 'O':{
            auto action = GenerateCommand(ActionKind::OpenPrev,prefix_count_);
            ResetState();
            return action;
        }
        case ':':{
            auto action = GenerateCommand(ActionKind::EnterCommandLine);
            ResetState();
            return action;
        }
        case 'x':{
            auto action = GenerateCommand(ActionKind::Delete,prefix_count_);
            ResetState();
            return action;
        }
        case 'X':{
            auto action = GenerateCommand(ActionKind::DeleteBefore,prefix_count_);
            ResetState();
            return action;
        }

        case 'G':{
            return MakeNormalMotion(MotionKind::LastLine);
        }
        case 'g':{
            state_ = ParserState::PendingG;
            return {};
        }
        case '$':{
            return MakeNormalMotion(MotionKind::LineEnd);
        }
        case '^':{
            return MakeNormalMotion(MotionKind::FirstNonBlank);
        };

        case 'd':{
            BeginOperator(OperatorKind::Delete);
            return {};
        }
        
        case 'c':{
            BeginOperator(OperatorKind::Change);
            return {};
        }
        
        case 'y':{
            BeginOperator(OperatorKind::Yank);
            return {};
        }
        case '<':{
            BeginOperator(OperatorKind::ShiftLeft);
            return {};
        }
        case '>':{
            BeginOperator(OperatorKind::ShiftRight);
            return {};
        }
        case 'D':{
            return MakeDirectOperator(OperatorKind::Delete,MotionKind::LineEnd);
        }
        
        case 'C':{
            return MakeDirectOperator(OperatorKind::Change,MotionKind::LineEnd);
        }
            
        case 'Y':{
            return MakeDirectOperator(OperatorKind::Yank,MotionKind::CurrentLine);
        }
        default:{
            ResetState();
            return{};
        }
    }
}
EditorAction NormalModeParser::FeedPendingG(KeyEvent key){
    if (key.code_ == KeyCode::Character && key.value_ == 'g') {
        return MakeNormalMotion(MotionKind::FirstLine);
    }
    ResetState();
    return {};
}

EditorAction NormalModeParser::FeedPendingOperator(KeyEvent key) {
    if (key.code_ == KeyCode::Backspace) {
        return FinishOperator(MotionKind::Backspace, false);
    }

    if (key.code_ != KeyCode::Character) {
        ResetState();
        return {};
    }

    const char value = key.value_;

    if (value >= '0' && value <= '9') {
        const std::size_t digit =
            static_cast<std::size_t>(value - '0');

        if (digit == 0 && !motion_count_explicit_) {
            return FinishOperator(MotionKind::LineStart, false);
        }

        ConsumeMotionDigit(digit);
        return {};
    }

    if (value == 'g') {
        state_ = ParserState::PendingOperatorG;
        return {};
    }

    if (value == 'd' && pending_operator_ == OperatorKind::Delete) {
        return FinishOperator(MotionKind::CurrentLine, true);
    }
    if (value == 'c' && pending_operator_ == OperatorKind::Change) {
        return FinishOperator(MotionKind::CurrentLine, true);
    }
    if (value == 'y' && pending_operator_ == OperatorKind::Yank) {
        return FinishOperator(MotionKind::CurrentLine, true);
    }
    if (value == '<' && pending_operator_ == OperatorKind::ShiftLeft) {
        return FinishOperator(MotionKind::CurrentLine, true);
    }
    if (value == '>' && pending_operator_ == OperatorKind::ShiftRight) {
        return FinishOperator(MotionKind::CurrentLine, true);
    }

    switch (value) {
    case 'h':
        return FinishOperator(MotionKind::Left, false);
    case 'j':
        return FinishOperator(MotionKind::Down, false);
    case 'k':
        return FinishOperator(MotionKind::Up, false);
    case 'l':
        return FinishOperator(MotionKind::Right, false);
    case '^':
        return FinishOperator(MotionKind::FirstNonBlank, false);
    case '$':
        return FinishOperator(MotionKind::LineEnd, false);
    case 'G':
        return FinishOperator(MotionKind::LastLine, false);
    case 'w':
        return FinishOperator(MotionKind::WordForward, false);
    case 'b':
        return FinishOperator(MotionKind::WordBackward, false);
    case 'e':
        return FinishOperator(MotionKind::WordEnd, false);
    case '%':
        return FinishOperator(MotionKind::MatchPair, false);
    case 'n':
        return FinishOperator(MotionKind::NextMatch, false);
    case 'N':
        return FinishOperator(MotionKind::PreviousMatch, false);
    default:
        ResetState();
        return {};
    }
}
EditorAction NormalModeParser::MakeNormalMotion(MotionKind motion) {
    EditorAction action;

    switch (motion) {
    case MotionKind::Backspace:
        action = GenerateMotion(Motion::Left, prefix_count_);
        break;
    case MotionKind::Left:
        action = GenerateMotion(Motion::Left, prefix_count_);
        break;
    case MotionKind::Down:
        action = GenerateMotion(Motion::Down, prefix_count_);
        break;
    case MotionKind::Up:
        action = GenerateMotion(Motion::Up, prefix_count_);
        break;
    case MotionKind::Right:
        action = GenerateMotion(Motion::Right, prefix_count_);
        break;

    case MotionKind::LineStart:
        action = GenerateCommand(ActionKind::JumpToColStart, 1);
        break;
    case MotionKind::FirstNonBlank:
        action = GenerateCommand(ActionKind::JumpToRealStart, 1);
        break;
    case MotionKind::LineEnd:
        action = GenerateCommand(ActionKind::JumpToColEnd,prefix_count_);
        break;
    case MotionKind::FirstLine:
        action = GenerateCommand(ActionKind::JumpToLineStart,prefix_count_);
        break;
    case MotionKind::LastLine:{
        // 现有 Editor 用 count == 0 表示无 count 的 G。
        action = GenerateCommand(ActionKind::JumpToLineEnd,prefix_count_explicit_ ? prefix_count_ : 0);
        break;
    }
    

    // 普通模式的这些 motion 要等 Editor 接入 MotionSpec 后再执行。
    // operator + motion 的解析已由 FinishOperator 处理。
    case MotionKind::WordForward:
    case MotionKind::WordBackward:
    case MotionKind::WordEnd:
    case MotionKind::MatchPair:
    case MotionKind::SearchForward:
    case MotionKind::SearchBackward:
    case MotionKind::NextMatch:
    case MotionKind::PreviousMatch:
    case MotionKind::CurrentLine:
        ResetState();
        return {};
    }
    action.motion_spec_ = MotionSpec{
        motion,
        prefix_count_,
        prefix_count_explicit_,
    };

    ResetState();
    return action;
}

EditorAction NormalModeParser::FinishOperator(MotionKind motion,bool doubled){
    //从当前储存的信息生成OperatorMotion并装在EditorAction里
    OperatorMotion operation;
    operation.operator_ = pending_operator_;
    operation.operator_count_ = operator_count_;
    operation.operator_count_explicit_ = operator_count_explicit_;

    operation.motion_ = MotionSpec{motion,motion_count_,motion_count_explicit_,};

    operation.doubled_ = doubled;

    EditorAction action;
    action.kind_ = ActionKind::Operate;
    action.operator_motion_ = operation;

    ResetState();
    return action;
}

EditorAction NormalModeParser::MakeDirectOperator(OperatorKind operation_kind,MotionKind motion){
    //生成DCY的OperatorMotion
    OperatorMotion operation;
    operation.operator_ = operation_kind;
    operation.operator_count_ = prefix_count_;
    operation.operator_count_explicit_ =prefix_count_explicit_;

    operation.motion_ = MotionSpec{motion,1,false,};

    operation.doubled_ = false;

    EditorAction action;
    action.kind_ = ActionKind::Operate;
    action.operator_motion_ = operation;

    ResetState();
    return action;
}

void NormalModeParser::BeginOperator(OperatorKind operation) {
    //进入输入operator后的状态
    pending_operator_ = operation;

    operator_count_ = prefix_count_;
    operator_count_explicit_ = prefix_count_explicit_;

    motion_count_ = 1;
    motion_count_explicit_ = false;

    prefix_count_ = 1;
    prefix_count_explicit_ = false;

    state_ = ParserState::PendingOperator;
}

void NormalModeParser::ConsumePrefixDigit(std::size_t digit) {
    if (!prefix_count_explicit_) {
        prefix_count_ = digit;
    } else {
        prefix_count_ = AppendDigit(prefix_count_, digit);
    }

    prefix_count_explicit_ = true;
}

void NormalModeParser::ConsumeMotionDigit(std::size_t digit) {
    if (!motion_count_explicit_) {
        motion_count_ = digit;
    } else {
        motion_count_ = AppendDigit(motion_count_, digit);
    }

    motion_count_explicit_ = true;
}

std::size_t NormalModeParser::AppendDigit(std::size_t value,std::size_t digit){
    if (value > (COUNT_MAX - digit) / 10) {
        return COUNT_MAX;
    }
    return value * 10 + digit;
}

EditorAction NormalModeParser::GenerateMotion(Motion motion, size_t count ) {
    return {ActionKind::Move, motion, std::optional<Count>(Count {count})};
}

EditorAction NormalModeParser::GenerateCommand(ActionKind kind, size_t count ) {
    return {kind, std::nullopt,std::optional<Count>(Count {count})};
}

void NormalModeParser::ResetState() {
    state_ = ParserState::Normal;

    prefix_count_ = 1;
    prefix_count_explicit_ = false;

    pending_operator_ = OperatorKind::Delete;
    operator_count_ = 1;
    operator_count_explicit_ = false;

    motion_count_ = 1;
    motion_count_explicit_ = false;
    // 清空其他所有待定前缀
}
} // namespace sjtu
