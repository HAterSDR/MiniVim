#include "Editor.hpp"
#include "TextLayout.hpp"

#include <algorithm>
#include <limits>
#include <algorithm>
#include <cctype>
#include <exception>

//以下提示均可用于Basic部分的实现,部分函数在Advanced部分中需要修改
//在该文件中,有些函数我们完整保留了正确的实现,有些函数去掉了一些,其余的完全需要你自己填写
namespace sjtu {

namespace {
//匿名namespace,提供了只给当前文件使用的辅助函数

std::string Trim(std::string value) {
    //去掉字符串两端的空白,保留中间的内容;全部是空白时返回空字符串
    //你可以分别从两端找到第一个非空白字符,注意反向迭代器转回正向迭代器时的边界
    size_t start{0}, end{value.size() - 1};
    for(;start < value.size(); start++){
        if(value[start]==' '||value[start]=='\t') continue;
        else break;
    }
    if(start == value.size()) return "";
    for(;end > 0; end--){
        if(value[end]==' '||value[end]=='\t') continue;
        else break;
    }
    return value.substr(start,end - start + 1);
}

//判断是否为ASCII可打印字符,Tab由插入模式另外处理
bool IsPrintable(char value) { return value >= 0x20U && value < 0x7FU; }

} // namespace

//用path初始化文件缓冲区,Terminal构造时会准备好终端输入环境
Editor::Editor(const std::filesystem::path& path) : buffer_(path), terminal_() {}

void Editor::Run() {
    //每轮先刷新画面,再读取并处理一个按键;退出循环后清屏
    while (running_) {
        RefreshScreen();
        ProcessKey(terminal_.ReadKey());
    }
    terminal_.ClearScreen();
}

//返回编辑器是否还需要继续运行
bool Editor::IsRunning() const noexcept { return running_; }

void Editor::RefreshScreen() {
    //1. 获取终端大小(GetScreenSize),更新窗口可显示的范围,并让光标落在可见区域内
    //2. 把当前模式、命令和提示打包成RenderState
    //3. 让Renderer生成一帧字符串,再交给Terminal输出
    //这里是你唯一需要调用Terminal中的接口的地方,请调用WriteOutput
    ScreenSize screensize_ = terminal_.GetScreenSize();
    window_.Resize(screensize_);
    window_.EnsureCursorVisible(buffer_);
    RenderState renderstate_{mode_, command_,message_};
    terminal_.WriteOutput(renderer_.Render(buffer_, window_, renderstate_));
}

void Editor::ProcessKey(KeyEvent key) {
    //1. (可选)先处理所有模式都能使用的Ctrl-Q,用于紧急退出
    //2. 按当前模式分发给命令行或插入模式的处理函数
    //3. Normal模式下清除旧提示,将按键交给parser,再执行生成的Action
    if(key.IsControl('Q')) running_ = false;
    if(mode_ == Mode::CommandLine){
        HandleCommandLine(key);
        return;
    }
    if(mode_ == Mode::Insert){
        HandleInsert(key);
        return;
    }
    message_ = "";
    Execute(normal_parser_.Feed(key));
}

void Editor::Execute(const EditorAction& action) {
    //根据Action的种类调用对应模块
    switch (action.kind_) {
    case ActionKind::None:
        return;
    case ActionKind::Move:{
        if (action.motion_spec_) {
            ApplyMotion(*action.motion_spec_);
            return;
        }
    }
        
    case ActionKind::InsertBefore:{
        //进入InsertMode,Editor自己就有对应方法
        InsertMode = action.kind_;
        if(action.count_->count > 1) isRecording = true;
        EnterInsert(window_.GetCursor(),action.count_->count);
        return;
    }
    case ActionKind::InsertAfter: {
        //从当前Char之后进入InsertMode
        //特判:如果Buffer表示当前Cursor所在的行是空的怎么办?
        InsertMode = action.kind_;
        if(action.count_->count > 1) isRecording = true;
        Position cursor_ = window_.GetCursor();
        if(buffer_.GetLineAt(cursor_.row_).size() == 0) EnterInsert(cursor_,action.count_->count);
        else{
            cursor_.column_++;
            EnterInsert(cursor_, action.count_->count);
        }
        return;
    }
    case ActionKind::InsertStart:{
        InsertMode = action.kind_;
        if(action.count_->count > 1) isRecording = true;
        Position cursor_ = window_.GetCursor();
        cursor_.column_ = buffer_.Find(cursor_.row_, 0, false);
        if(cursor_.column_ == buffer_.GetLineAt(cursor_.row_).size()) cursor_.column_ = 0;
        EnterInsert(cursor_,action.count_->count);
        return;
    }
    case ActionKind::InsertLast:{
        InsertMode = action.kind_;
        if(action.count_->count > 1) isRecording = true;
        Position cursor_ = window_.GetCursor();
        cursor_.column_ = buffer_.GetLineAt(cursor_.row_).size();
        EnterInsert(cursor_,action.count_->count);
        return;
    }
    case ActionKind::OpenNext:{
        InsertMode = action.kind_;
        if(action.count_->count > 1) isRecording = true;
        Position cursor_ = window_.GetCursor();
        buffer_.SplitLine(cursor_.row_,buffer_.GetLineAt(cursor_.row_).size());
        cursor_.column_ = 0;
        cursor_.row_ = cursor_.row_+1;
        EnterInsert(cursor_,action.count_->count);
        return;
    }
    case ActionKind::OpenPrev:{
        InsertMode = action.kind_;
        if(action.count_->count > 1) isRecording = true;
        Position cursor_ = window_.GetCursor();
        buffer_.SplitLine(cursor_.row_,0);
        cursor_.column_ = 0;
        EnterInsert(cursor_,action.count_->count);
        return;
    }
    case ActionKind::EnterCommandLine:
        //进入Command Mode
        //记得清空当前的message之类的遗留状态
        mode_ = Mode::CommandLine;
        message_ = "";
        command_ = "";
        return;
    case ActionKind::Delete:{
        Position cursor_ = window_.GetCursor();
        for(size_t i = 0; i < action.count_->count;i++){
            if(cursor_.column_ >= buffer_.GetLineAt(cursor_.row_).size()) break;
            buffer_.EraseCharacter(cursor_.row_, cursor_.column_);
        }
        window_.SetCursor(buffer_,cursor_,false);
        return;
    }
    //删除当前字符
    case ActionKind::DeleteBefore:{
        Position cursor_ = window_.GetCursor();
        if(cursor_.column_ == 0) return;
        for(size_t i = 0; i < action.count_->count && window_.GetCursor().column_ > 0;i++){
            buffer_.EraseCharacter(cursor_.row_, window_.GetCursor().column_ - 1);
            window_.ApplyMotion(buffer_,Motion::Left,1);
        }
        return;
    }
    case ActionKind::PutAfter:{
        size_t count = action.count_ ? action.count_->count : 1;
        ExecutePut(false, count);
        return;
    }
    case ActionKind::PutBefore:{
        size_t count = action.count_ ? action.count_->count : 1;
        ExecutePut(true, count);
        return;
    }
    case ActionKind::Operate:{
        if(action.operator_motion_){
            ExecuteOperator(*action.operator_motion_);
        }
        return;
    }
    }
    
    
}
void Editor::MultipleExecute(size_t count){
    //用于反复执行动作
    isReplaying = true;

    if (InsertMode == ActionKind::OpenNext || InsertMode == ActionKind::OpenPrev) {
        for (size_t i = 1; i < count; i++) {
            if (InsertMode == ActionKind::OpenPrev) {
                // O 的后续重复：在当前插入结果的下方开行
                Position p = window_.GetCursor();
                buffer_.SplitLine(p.row_, buffer_.GetLineAt(p.row_).size());
                window_.SetCursor(buffer_, Position{p.row_ + 1, 0}, true, false);
            } else {
                // o 的回放继续使用原来的逻辑
                Execute(EditorAction{InsertMode, std::nullopt, Count{1}});
            }
            // 新行准备好后，再回放输入内容
            for (auto k : recorded_action) {
                HandleInsert(k);
            }
        }
    }
    else {
        for(size_t i = 1; i < count; i++){
            for(auto k : recorded_action) HandleInsert(k);
        }
    }
    if (recorded_action.empty()) {
        isReplaying = false;
        Replay_Count = 1;
        isRecording = false;
        recorded_action.clear();
        return;
    }

    isReplaying = false;
    window_.EnsureCursorVisible(buffer_);
    Replay_Count = 1;
    isRecording = false;
    recorded_action.clear();
};
//Insert模式下Editor对于KeyEvent的处理.
void Editor::HandleInsert(KeyEvent key) {
    //在该函数中你需要同时照顾Buffer和Window的状态
    //1. 若是Escape退出插入模式
    //2. Enter在光标处分行,光标移动到新行开头
    //3. Backspace删除前一个字符;若在行首且不是第一行,则与上一行合并
    //4. 可打印字符和Tab插入当前位置,光标向后移动一列
    //修改内容后记得同步Window中的光标,插入模式允许光标位于line.size()
    Position cursor_ = window_.GetCursor();
    if(key.code_ == KeyCode::Escape) {
        if(isRecording && !isReplaying) MultipleExecute(Replay_Count);
        LeaveInsert();
        return;
    }
    const auto record = [&] {
        if (isRecording && !isReplaying) {
            recorded_action.push_back(key);
        }
    };
    if(key.code_ == KeyCode::Enter){
        record();
        buffer_.SplitLine(cursor_.row_, cursor_.column_);
        Position newcursor_{cursor_.row_ + 1, 0uLL};
        window_.SetCursor(buffer_, newcursor_, true, !isReplaying);
        return;
    }
    if(key.code_ == KeyCode::Delete){
        if(cursor_.column_ < buffer_.GetLineAt(cursor_.row_).size()) {
            record();
            buffer_.EraseCharacter(cursor_.row_, cursor_.column_);
            window_.SetCursor(buffer_, cursor_, true, !isReplaying);
        }
        return;
    }
    if(key.code_ == KeyCode::Backspace){
        if(cursor_.column_ == 0){
            if(cursor_.row_ == 0) return;
            else{
                record();   
                Position newcurosr_{cursor_.row_ - 1, buffer_.GetLineAt(cursor_.row_ - 1).size()};
                window_.SetCursor(buffer_, newcurosr_,true,!isReplaying);
                buffer_.JoinLine(cursor_.row_-1);
                return;
            }
        }
        record();
        buffer_.EraseCharacter(cursor_.row_, cursor_.column_ - 1);
        Position newcurosr_{cursor_.row_, cursor_.column_ - 1};
        window_.SetCursor(buffer_, newcurosr_, true, !isReplaying);
        return;
    }
    if(IsPrintable(key.value_)||key.value_ == '\t'){
        record();
        Position newcursor_{cursor_.row_, cursor_.column_ + 1};
        buffer_.InsertCharacter(cursor_.row_, cursor_.column_ , key.value_);
        window_.SetCursor(buffer_, newcursor_, true, !isReplaying);
    }
}
void Editor::EnterInsert(Position position,size_t count) {
    //切换到Insert模式,设置插入位置并清除旧提示;允许光标停在行尾字符之后
    //若有count则记录count
    mode_ = Mode::Insert;
    message_ = "";
    if (!isReplaying) {
        Replay_Count = std::max<size_t>(1, count);
        isRecording = Replay_Count > 1;
        recorded_action.clear();
    }
    window_.SetCursor(buffer_, position,true, !isReplaying);
}

void Editor::LeaveInsert() {
    //从插入位置回到Normal模式的字符位置:不在行首时先左移一列,再限制光标范围
    mode_ = Mode::Normal;
    Position cursor_ = window_.GetCursor();
    if (cursor_.column_ > 0) {
        --cursor_.column_;
    }
    window_.SetCursor(buffer_, cursor_, false);
    return;
}



void Editor::HandleCommandLine(KeyEvent key) {
    //命令内容保存在command_中,不修改Buffer
    //Escape取消命令,Enter执行命令,Backspace/Delete删除末尾字符,可打印字符追加到末尾
    //注意空命令不能再删除字符
    if(key.code_ == KeyCode::Escape) {
        LeaveCommandLine();
        return;
    }
    if(key.code_ == KeyCode::Enter){
        ExecuteCommandLine();
        return;
    }
    if(key.code_ == KeyCode::Backspace||key.code_ == KeyCode::Delete){
        if(command_ == "") return;
        command_.erase(command_.size()-1);
        return;
    }
    if(IsPrintable(key.value_)){
        command_.push_back(key.value_);
        return;
    } 
    
}

void Editor::ExecuteCommandLine() {
    //1. 保存去掉首尾空白后的命令(用trim),再退出命令行模式,因为退出会清空command_
    //2. 空命令直接返回,否则按第一个空格或Tab拆成命令名和参数
    //3. 在Basic部分中你会发现最后命令就一个命令名,直接根据要求的命令名执行
    //4. 无法识别的命令写入message_,供下一次刷新显示
    std::string TrueCommand = Trim(command_);
    LeaveCommandLine();
    if(TrueCommand == "") return;
    std::string command_name, parameter;
    std::istringstream iss(TrueCommand);
    iss >> command_name  >> parameter;
    if(command_name == "wq"){
        bool save = SaveBuffer(parameter);
        if(save) running_ = false;
        return;
    }
    if(command_name == "q!"||command_name =="quit!") {
        running_ = false;
        return;
    }
    message_ = TrueCommand;
    return;
    //命令咋执行？？
}

void Editor::LeaveCommandLine() {
    //恢复Normal模式并清空正在输入的命令
    command_ = "";
    mode_ = Mode::Normal;
}


bool Editor::SaveBuffer(const std::filesystem::path& path) {
    //1. path为空时调用Save,否则调用SaveAs
    //2. 捕获保存时的异常,把错误写入message_并返回false
    //3. 成功后生成包含文件名和行数的提示,返回true,供wq判断是否可以退出
    try{
        if(path.empty()){
            buffer_.Save();
        }
        else buffer_.SaveAs(path);
    }
    catch(const std::exception& error){
        message_ = error.what();
        return false;
    }
    message_ = buffer_.GetDisplayName() + std::to_string(buffer_.GetLineCount());
    return true;
    
    
}



void Editor::ApplyMotion(const MotionSpec& motion){
    MotionContext context;
    context.for_operator_ = false;
    context.desired_column_ = window_.GetDesiredColumn();

    const Position origin = window_.GetCursor();
    const MotionResult result = ResolveMotion(origin, motion, context);
    if (!result.success_) {
        // 普通 [count]$ 的特殊失败规则。
        if (result.curswant_policy_ == CurswantPolicy::EndOfLine) {
            window_.SetDesiredColumn(std::numeric_limits<std::size_t>::max());
        }
        return;
    }
    const size_t old_desired_column = window_.GetDesiredColumn();
     // 暂时关闭自动滚动，等期望列策略处理完再滚动。
    window_.SetCursor(buffer_,result.target_,false,false);
    switch(result.curswant_policy_){
        case CurswantPolicy::Keep:
            window_.SetDesiredColumn(old_desired_column);
            break;
        case CurswantPolicy::Actual:{
            const Position& cursor = window_.GetCursor();
            const std::string& line = buffer_.GetLineAt(cursor.row_);

            window_.SetDesiredColumn(GetCursorVisualCol(line, cursor.column_));
            break;
        }
        case CurswantPolicy::EndOfLine:{
        window_.SetDesiredColumn(std::numeric_limits<std::size_t>::max());
        break;
        }
    }
    window_.EnsureCursorVisible(buffer_);
}

MotionResult Editor::ResolveMotion(Position origin,const MotionSpec& motion,const MotionContext& context) const{
    //处理在 origin 位置处的 Motion, 返回 MotionResult
    MotionResult result;
    result.success_ = true;
    result.target_ = origin;
    result.range_type_ = RangeType::CharacterwiseExclusive;
    result.curswant_policy_ = CurswantPolicy::Actual;
    const size_t count = std::max<size_t>(1, motion.count_);

    const size_t last_row =buffer_.GetLineCount() - 1;

    const std::string& origin_line = buffer_.GetLineAt(origin.row_);
    switch (motion.kind_) {
        case MotionKind::Left:
        case MotionKind::Backspace: {
            result.target_.column_ = count > origin.column_ ? 0 : origin.column_ - count;

            if (result.target_.column_ == origin.column_) {
                result.curswant_policy_ = CurswantPolicy::Keep;
            }
            return result;
        }

        case MotionKind::Right: {
            if (origin_line.empty()) {
                result.target_.column_ = 0;
                result.curswant_policy_ = CurswantPolicy::Keep;
                return result;
            }

            const size_t last_column = origin_line.size() - 1;

            if (context.for_operator_) {
                // operator l 的终点允许是行尾插入位置。
                result.target_.column_ = std::min(origin.column_ + count, origin_line.size());
            } else {
                // 普通 l 不能停在最后一个字符之后。
                result.target_.column_ = std::min(origin.column_ + count, last_column);
            }

            if (result.target_.column_ == origin.column_) {
                result.curswant_policy_ = CurswantPolicy::Keep;
            }
            return result;
        }

        case MotionKind::Down:
        case MotionKind::Up: {
            // operator motion 在起点已经位于对应文件边界时失败。
            if (context.for_operator_ && motion.kind_ == MotionKind::Down && origin.row_ == last_row) {
                result.success_ = false;
                result.curswant_policy_ = CurswantPolicy::Keep;
                return result;
            }

            if (context.for_operator_ && motion.kind_ == MotionKind::Up && origin.row_ == 0) {
                result.success_ = false;
                result.curswant_policy_ = CurswantPolicy::Keep;
                return result;
            }

            if (motion.kind_ == MotionKind::Down) {
                const size_t distance_to_end = last_row - origin.row_;

                result.target_.row_ = count > distance_to_end ? last_row : origin.row_ + count;
            } else {
                result.target_.row_ = count > origin.row_ ? 0 : origin.row_ - count;
            }

            const std::string& target_line = buffer_.GetLineAt(result.target_.row_);

            result.target_.column_ = RenderColumnToBufferColumn(target_line, context.desired_column_);

            if (!target_line.empty()) {
                result.target_.column_ = std::min(result.target_.column_,target_line.size() - 1);
            } else {
                result.target_.column_ = 0;
            }

            result.range_type_ = context.for_operator_ ? RangeType::Linewise : RangeType::CharacterwiseExclusive;

            result.curswant_policy_ = CurswantPolicy::Keep;
            return result;
        }

        case MotionKind::LineStart:
            result.target_.column_ = 0;
            return result;

        case MotionKind::FirstNonBlank: {
            size_t column = 0;

            while (column < origin_line.size() && origin_line[column] == ' '){
                ++column;
            }
            if (!origin_line.empty() && column == origin_line.size()) {
                column = origin_line.size() - 1;
            }

            result.target_.column_ = column;
            return result;
        }

        case MotionKind::LineEnd: {
            size_t target_row = origin.row_;

            // count 解释为“当前行加上后续 count-1 行”。
            if (motion.count_explicit_ && count > 1) {
                if (origin.row_ == last_row) {
                    result.success_ = false;
                    result.curswant_policy_ = context.for_operator_ ? CurswantPolicy::Keep : CurswantPolicy::EndOfLine;
                    return result;
                }

                const size_t distance_to_end = last_row - origin.row_;

                target_row = count - 1 > distance_to_end ? last_row : origin.row_ + count - 1;
            }

            const std::string& target_line = buffer_.GetLineAt(target_row);

            result.target_.row_ = target_row;
            result.target_.column_ = target_line.empty() ? 0 : target_line.size() - 1;

            result.range_type_ = RangeType::CharacterwiseInclusive;
            result.curswant_policy_ = CurswantPolicy::EndOfLine;
            return result;
        }

        case MotionKind::FirstLine:
        case MotionKind::LastLine: {
            size_t target_row = 0;

            if (motion.count_explicit_) {
                // 显式 count 表示行号
                target_row = std::min(count - 1, last_row);
            } else if (motion.kind_ == MotionKind::LastLine) {
                // 无 count 的 G 到末行，无 count 的 gg 到首行
                target_row = last_row;
            }

            const std::string& target_line = buffer_.GetLineAt(target_row);

            std::size_t column = 0;
            while (column < target_line.size() && target_line[column] == ' '){
                ++column;
            }

            if (!target_line.empty() &&
                column == target_line.size()) {
                column = target_line.size() - 1;
            }

            result.target_ = Position{target_row, column};
            result.range_type_ = context.for_operator_ ? RangeType::Linewise : RangeType::CharacterwiseExclusive;
            result.curswant_policy_ = CurswantPolicy::Actual;
            return result;
        }

        // 后续阶段实现这些 motion。
        case MotionKind::WordForward:
        case MotionKind::WordBackward:
        case MotionKind::WordEnd:
        case MotionKind::WordEndBackward:
        case MotionKind::BigWordForward:
        case MotionKind::BigWordBackward:
        case MotionKind::BigWordEnd:
        case MotionKind::BigWordEndBackward:
            return ResolveWordMotion(origin, motion, context);
        
        case MotionKind::MatchPair:
            return ResolvePercentMotion(origin, motion);
    
        case MotionKind::SearchForward:
        case MotionKind::SearchBackward:
        case MotionKind::NextMatch:
        case MotionKind::PreviousMatch:
            result.success_ = false;
            result.curswant_policy_ = CurswantPolicy::Keep;
            return result;
        }

        result.success_ = false;
        result.curswant_policy_ = CurswantPolicy::Keep;
        return result;

}
MotionResult Editor::ResolveWordMotion(Position origin, const MotionSpec& motion, const MotionContext& context) const {
    const auto less = [](Position a, Position b) {
        if (a.row_ != b.row_) {
            return a.row_ < b.row_;
        }
        return a.column_ < b.column_;
    };

    const bool big_word =
        motion.kind_ == MotionKind::BigWordForward ||
        motion.kind_ == MotionKind::BigWordBackward ||
        motion.kind_ == MotionKind::BigWordEnd ||
        motion.kind_ == MotionKind::BigWordEndBackward;

    const auto word_class = [big_word](char ch) {
        if (ch == ' ' || ch == '\t') {
            return 0;
        }

        if (big_word) {
            return 1;
        }
        if ((ch >= 'a' && ch <= 'z') ||
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '_') {
            return 1;
        }
        return 2;
    };
    const bool backward =
        motion.kind_ == MotionKind::WordBackward ||
        motion.kind_ == MotionKind::WordEndBackward ||
        motion.kind_ == MotionKind::BigWordBackward ||
        motion.kind_ == MotionKind::BigWordEndBackward;

    bool at_end =
        motion.kind_ == MotionKind::WordEnd ||
        motion.kind_ == MotionKind::WordEndBackward ||
        motion.kind_ == MotionKind::BigWordEnd ||
        motion.kind_ == MotionKind::BigWordEndBackward;

    const bool forward_start = !backward && !at_end;

    const auto& first_line =
        buffer_.GetLineAt(origin.row_);

    // 非空白位置上的 cw/cW 按 ce/cE 处理
    if (context.for_operator_ &&
        context.operator_ == OperatorKind::Change &&
        forward_start &&
        origin.column_ < first_line.size() &&
        word_class(first_line[origin.column_]) != 0) {
        at_end = true;
    }

    // 收集当前 motion 所需要的 word/WORD 边界
    std::vector<Position> points;

    for (size_t row = 0;
         row < buffer_.GetLineCount();
         ++row) {
        const auto& line = buffer_.GetLineAt(row);

        // w/b/ge/W/B/gE 把空行视作一个 word
        // e/E 跳过空行
        if (line.empty() && (!at_end || backward)) {
            points.push_back(Position{row, 0});
        }

        for (size_t col = 0; col < line.size(); ++col) {
            const int class_ = word_class(line[col]);

            if (class_ == 0) {
                continue;
            }

            const bool boundary = at_end
                ? (col + 1 == line.size() || word_class(line[col + 1]) != class_) : (col == 0 || word_class(line[col - 1]) != class_);

            if (boundary) {
                points.push_back(Position{row, col});
            }
        }
    }

    const size_t count = std::max<size_t>(1, motion.count_);

    MotionResult result;
    result.success_ = true;
    result.curswant_policy_ = CurswantPolicy::Actual;

    result.range_type_ = at_end ? RangeType::CharacterwiseInclusive : RangeType::CharacterwiseExclusive;

    if (backward) {
        // b/B/ge/gE：目标必须严格位于 origin 前面
        const size_t index = std::lower_bound(points.begin(), points.end(),origin, less) - points.begin();

        result.target_ = count > index ? Position{0, 0} : points[index - count];

        return result;
    }

    const size_t last_row = buffer_.GetLineCount() - 1;

    const auto& last_line = buffer_.GetLineAt(last_row);

    const Position eof{last_row, last_line.empty() ? 0 : last_line.size() - 1};

    // w/W/e/E：目标必须严格位于 origin 后面。
    const size_t begin = std::upper_bound(points.begin(), points.end(),origin, less) - points.begin();

    const size_t available = points.size() - begin;

    const auto forward = [&](size_t steps) -> Position {
        if (steps == 0) {
            return origin;
        }

        if (steps > available) {
            return eof;
        }

        return points[begin + steps - 1];
    };

    result.target_ = forward(count);

    if (context.for_operator_ && !at_end) {
        const Position before = forward(count - 1);
        const auto& line =
            buffer_.GetLineAt(before.row_);

        const bool crosses_line =
            !line.empty() &&
            before.column_ < line.size() &&
            word_class(line[before.column_]) != 0 &&
            (result.target_.row_ > before.row_ ||
             count > available);

        if (crosses_line || count > available) {
            // 使用行尾插入位置作为 exclusive 终点
            // 包含最后字符，但不包含换行
            result.target_ = crosses_line ? Position{before.row_, line.size()} : Position{last_row, last_line.size()};
        }
    }

    return result;
}
MotionResult Editor::ResolvePercentMotion(Position origin, const MotionSpec& motion) const{
    MotionResult result;
    result.success_ = false;
    result.target_ = origin;
    result.curswant_policy_ = CurswantPolicy::Keep;
    return result;
};
void Editor::ExecuteOperator(const OperatorMotion& operation){
     // 保存操作前的位置。这里复制 Position，不保存引用。
    const Position origin = window_.GetCursor();

    //合并 operator 和 motion 两侧的 count。
    constexpr std::size_t COUNT_MAX = 1000000;

    const std::size_t operator_count = operation.operator_count_;
    const std::size_t motion_count = operation.motion_.count_;

    MotionSpec effective_motion = operation.motion_;

    if (operator_count > COUNT_MAX / motion_count) {
        effective_motion.count_ = COUNT_MAX;
    } else {
        effective_motion.count_ =
            operator_count * motion_count;
    }

    effective_motion.count_explicit_ =
        operation.operator_count_explicit_ ||
        operation.motion_.count_explicit_;

    //得到 motion 结果。
    MotionResult result;

    const bool current_line_operation = operation.doubled_ || effective_motion.kind_ == MotionKind::CurrentLine;

    if (current_line_operation) {
        // dd、cc、yy、<<、>> 和 Y
        // 从当前行开始，处理 effective_count 行
        const std::size_t last_row = buffer_.GetLineCount() - 1;
        const std::size_t available_below = last_row - origin.row_;

        const std::size_t rows_below = std::min(effective_motion.count_ - 1,available_below);

        result.success_ = true;
        result.target_ = Position{origin.row_ + rows_below, 0};
        result.range_type_ = RangeType::Linewise;
        result.curswant_policy_ = CurswantPolicy::Keep;
    } else {
        MotionContext context;
        context.for_operator_ = true;
        context.operator_ = operation.operator_;
        context.desired_column_ = window_.GetDesiredColumn();

        result = ResolveMotion(origin, effective_motion, context);
    }
    // operator 的 motion 失败
    if (!result.success_) {
        return;
    }
    // 用操作前的位置和 motion 目标构造范围。
    TextRange range = BuildRange(origin, result);

    if (current_line_operation) {
        // yy / Y 即使只复制当前行，也应保留原光标
        range.forward_ = true;
    }
    // 处理成功但范围为空的情况。
    if (range.empty_) {
        if (operation.operator_ == OperatorKind::Change) {
            // 空 Change 由 ExecuteChange 原地进入 Insert。
            ExecuteChange(range);
        }
        return;
    }
    //首末位置前后均为空 处理 d 自动转换为 linewise
    if (operation.operator_ == OperatorKind::Delete && range.type_ != RangeType::Linewise && range.start_.row_ != range.end_.row_) {

        const std::string& first_line = buffer_.GetLineAt(range.start_.row_);
        const std::string& last_line = buffer_.GetLineAt(range.end_.row_);

        const auto is_blank = [](char ch) {
            return ch == ' ' || ch == '\t';
        };

        const bool prefix_is_blank = std::all_of(first_line.begin(),first_line.begin() + range.start_.column_, is_blank);

        // 找到结束行中，第一个不属于删除范围的位置。
        std::size_t suffix_begin = range.end_.column_;

        if (range.type_ == RangeType::CharacterwiseInclusive && suffix_begin < last_line.size()) {
            ++suffix_begin;
        }

        const bool suffix_is_blank = std::all_of(last_line.begin() + suffix_begin, last_line.end(), is_blank);

        if (prefix_is_blank && suffix_is_blank) {
            range.type_ = RangeType::Linewise;
            range.start_.column_ = 0;
            range.end_.column_ = 0;
        }
    }
    // 执行 operator
    switch (operation.operator_) {
        case OperatorKind::Delete:
            ExecuteDelete(range);
            return;

        case OperatorKind::Change:
            ExecuteChange(range);
            return;

        case OperatorKind::Yank:
            ExecuteYank(range);
            return;

        case OperatorKind::ShiftLeft:
            ExecuteShift(range, false);
            return;

        case OperatorKind::ShiftRight:
            ExecuteShift(range, true);
            return;
    }
};

void Editor::ExecuteDelete(const TextRange& range){
    // characterwise exclusive 的空范围不产生任何效果，
    if (range.empty_) {
        return;
    }
    // 必须在删除前保存文本
    unnamed_register_ = buffer_.GetText(range);
    unnamed_register_type_ = range.type_ == RangeType::Linewise ? RegisterType::Linewise : RegisterType::Characterwise;

    buffer_.EraseRange(range);

    if (range.type_ == RangeType::Linewise) {
        // 删除后，原范围下方的内容会移动到 start.row_
        // 如果删到了文件末尾，则取新的最后一行
        const std::size_t row = std::min(range.start_.row_, buffer_.GetLineCount() - 1);

        const std::string& line = buffer_.GetLineAt(row);
        std::size_t column = 0;
        // 删除后的 linewise 光标取第一个非空白字符
        while (column < line.size() &&(line[column] == ' ' ||line[column] == '\t')) {
            ++column;
        }
        // 停在最后一个字符。
        if (!line.empty() && column == line.size()) {
            column = line.size() - 1;
        }
        window_.SetCursor(buffer_, Position{row, column},false);
        return;
    }

    // characterwise 删除后回到范围起点
    window_.SetCursor(buffer_, range.start_, false);
};
void Editor::ExecuteChange(const TextRange& range){
    if (range.empty_) {
        // 空的 characterwise exclusive range
        // 不删除、不覆盖寄存器，直接原地进入 Insert
        const Position cursor = window_.GetCursor();

        InsertMode = ActionKind::InsertBefore;
        EnterInsert(cursor, 1);
        return;
    }

    // 必须在删除前保存文本
    unnamed_register_ = buffer_.GetText(range);
    unnamed_register_type_ =
        range.type_ == RangeType::Linewise ? RegisterType::Linewise : RegisterType::Characterwise;

    if (range.type_ == RangeType::Linewise) {
        // 删除完整行，并在原范围位置保留一条空行
        buffer_.ReplaceLineRange(range.start_.row_, range.end_.row_, {""});

        const Position cursor{range.start_.row_, 0};

        window_.SetCursor(buffer_, cursor, true);

        InsertMode = ActionKind::InsertBefore;
        EnterInsert(cursor, 1);
        return;
    }

    // characterwise change
    // 删除范围后，在范围起点进入 Insert
    buffer_.EraseRange(range);

    const Position cursor = range.start_;

    window_.SetCursor(buffer_, cursor, true);

    InsertMode = ActionKind::InsertBefore;
    EnterInsert(cursor, 1);
};
void Editor::ExecuteYank(const TextRange& range){
    if (range.empty_) {
        return;
    }
    unnamed_register_ = buffer_.GetText(range);
    unnamed_register_type_ =
        range.type_ == RangeType::Linewise ? RegisterType::Linewise : RegisterType::Characterwise;

    if (range.type_ != RangeType::Linewise) {
        // characterwise yank 后回到范围在文本顺序中的起点
        window_.SetCursor(buffer_, range.start_, false);
        return;
    }
    if (range.forward_) {
        // 向后 yank：保留原光标位置
        return;
    }
    // 向前 yank：回到 motion 的目标位置
    // range.target_ 保存的是排序前的 motion 目标 
    window_.SetCursor(buffer_, range.target_, false);
};
void Editor::ExecuteShift(const TextRange& range, bool right){
     // 空的 characterwise exclusive range 不缩进
    if (range.empty_) {
        return;
    }
    size_t first = range.start_.row_;
    size_t last = range.end_.row_;

    if (first != last && range.type_ == RangeType::CharacterwiseExclusive && range.end_.column_ == 0) {
        // exclusive range 的终点在后续行第 0 列时 终点行不属于实际受影响的行
        --last;
    }
    if (last < first) {
        return;
    }
    std::vector<std::string> replacement;

    for (size_t row = first; row <= last; ++row) {
        const std::string& line = buffer_.GetLineAt(row);
        // 空行保持为空
        if (line.empty()) {
            replacement.push_back("");
            continue;
        }
        // 统计前导空格和 Tab 的显示宽度。
        size_t byte_count = 0;
        size_t screen_width = 0;

        while (byte_count < line.size() && (line[byte_count] == ' ' || line[byte_count] == '\t')) {
            screen_width = NextScreenColumn(screen_width, line[byte_count]);
            ++byte_count;
        }

        const std::size_t new_width = right ? screen_width + tabStop : (screen_width > tabStop ? screen_width - tabStop : 0);

        replacement.emplace_back(new_width, ' ');

        replacement.back() += line.substr(byte_count);
    }

    buffer_.ReplaceLineRange(first, last, replacement);
    // Shift 完成后，光标到第一条受影响行
    const std::string& first_line = buffer_.GetLineAt(first);
    size_t cursor_column = 0;

    while (cursor_column < first_line.size() && first_line[cursor_column] == ' ') {
        ++cursor_column;
    }
    // 全部是空格时，停在最后一个字符
    if (!first_line.empty() && cursor_column == first_line.size()) {
        cursor_column = first_line.size() - 1;
    }
    window_.SetCursor(buffer_, Position{first, cursor_column}, false);
};
void Editor::ExecutePut(bool before, size_t count){
    if (unnamed_register_.empty() || count == 0) {
        return;
    }

    std::string text;

    for (size_t i = 0; i < count; ++i) {
        text += unnamed_register_;
    }

    const Position origin = window_.GetCursor();
    const std::string line = buffer_.GetLineAt(origin.row_);

    std::vector<std::string> rows;
    size_t start = 0;

    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') {
            rows.push_back(text.substr(start, i - start));
            start = i + 1;
        }
    }

    if (unnamed_register_type_ == RegisterType::Linewise) {
        // linewise 寄存器末尾的 '\n' 是行结束标记 
        if (start < text.size()) {
            rows.push_back(text.substr(start));
        }

        if (rows.empty()) {
            return;
        }

        const std::string first_inserted = rows.front();
        size_t cursor_row = origin.row_;

        if (before) {
            // 新行在当前行之前
            rows.push_back(line);
        } else {
            // 新行在当前行之后
            rows.insert(rows.begin(), line);
            ++cursor_row;
        }

        buffer_.ReplaceLineRange(origin.row_, origin.row_, rows);

        size_t cursor_column = 0;

        while (cursor_column < first_inserted.size() &&
               (first_inserted[cursor_column] == ' ' ||
                first_inserted[cursor_column] == '\t')) {
            ++cursor_column;
        }

        if (!first_inserted.empty() &&
            cursor_column == first_inserted.size()) {
            --cursor_column;
        }

        window_.SetCursor(buffer_, Position{cursor_row, cursor_column}, false);
        return;
    }

    // characterwise：保留最后一个 '\n' 后的片段
    rows.push_back(text.substr(start));

    const size_t column = line.empty() ? 0 : origin.column_ + (before ? 0 : 1);

    Position cursor;
    cursor.row_ = origin.row_ + rows.size() - 1;

    cursor.column_ = rows.back().empty() ? 0 : rows.back().size() - 1;

    if (rows.size() == 1) {
        cursor.column_ += column;
    }

    rows.front().insert(0, line.substr(0, column));
    rows.back() += line.substr(column);

    buffer_.ReplaceLineRange(origin.row_, origin.row_, rows);

    window_.SetCursor(buffer_, cursor, false);
}

TextRange Editor::BuildRange(Position origin, const MotionResult& result) const{
    TextRange range;
    range.target_ = result.target_;
    range.type_ = result.range_type_;
    //比较位置前后
    const auto position_less = [](Position lhs, Position rhs) {
        if (lhs.row_ != rhs.row_) {
            return lhs.row_ < rhs.row_;
        }
        return lhs.column_ < rhs.column_;
    };
    // true 表示 motion 目标在 origin 之后或与 origin 重合
    range.forward_ = !position_less(result.target_, origin);

    if (result.range_type_ == RangeType::Linewise) {
        // Linewise 范围按完整行表示
        range.start_.row_ = std::min(origin.row_, result.target_.row_);
        range.start_.column_ = 0;

        range.end_.row_ = std::max(origin.row_, result.target_.row_);
        range.end_.column_ = 0;

        range.empty_ = false;
        return range;
    }
    // Characterwise 范围先按文本顺序排列端点。
    if (position_less(result.target_, origin)) {
        range.start_ = result.target_;
        range.end_ = origin;
    } else {
        range.start_ = origin;
        range.end_ = result.target_;
    }
    if (result.range_type_ == RangeType::CharacterwiseExclusive) {
        // Exclusive 的实际区间是 [start_, end_)
        range.empty_ =
            range.start_.row_ == range.end_.row_ &&
            range.start_.column_ == range.end_.column_;
        return range;
    }
    // Inclusive 包含两端字符
    // 范围完全落在空行位置时为空
    range.empty_ =
        range.start_.row_ == range.end_.row_ &&
        buffer_.GetLineAt(range.start_.row_).empty();
    return range;
};

} // namespace sjtu
