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
        if (action.motion_ && action.count_) {
            window_.ApplyMotion(buffer_,*(action.motion_), action.count_->count);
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
    case ActionKind::JumpToLineStart:
    case ActionKind::JumpToLineEnd:{
        Position new_cursor = window_.GetCursor();
        if(action.kind_ == ActionKind::JumpToLineStart) {
            new_cursor.row_ = action.count_->count > 0 ? action.count_->count - 1:0;
        }
        else{
            new_cursor.row_ = action.count_->count > 0 ? action.count_->count - 1 : buffer_.GetLineCount() - 1;
        }
        size_t col = buffer_.Find(new_cursor.row_, 0, false);
        if(buffer_.GetLineAt(new_cursor.row_).empty()) {
            col = 0;
        } else if(col == buffer_.GetLineAt(new_cursor.row_).size()) {
            col = buffer_.GetLineAt(new_cursor.row_).size() - 1;
        }
        window_.SetCursor(buffer_, Position{new_cursor.row_, col}, false);
        return;
    }
    case ActionKind::JumpToColStart:{
        Position cursor_ = window_.GetCursor();
        window_.ApplyMotion(buffer_,Motion::Left,buffer_.GetLineAt(cursor_.row_).size());
        window_.SetDesiredColumn(0);
        return;
    }
        
    case ActionKind::JumpToColEnd:{
        
        Position cursor_ = window_.GetCursor();
        if(action.count_->count >= 2 && cursor_.row_ == buffer_.GetLineCount()-1){
            window_.SetDesiredColumn(SIZE_MAX);
            return;
        }
        if(action.count_->count > 0) window_.ApplyMotion(buffer_,Motion::Down, action.count_->count - 1);  
        cursor_ = window_.GetCursor();
        window_.ApplyMotion(buffer_,Motion::Right,buffer_.GetLineAt(cursor_.row_).size());
        window_.SetDesiredColumn(SIZE_MAX);
        return;
    }
    case ActionKind::JumpToRealStart:{
        Position cursor_ = window_.GetCursor();
        size_t realstart = buffer_.Find(cursor_.row_,0,false);
        if(realstart == buffer_.GetLineAt(cursor_.row_).size() &&
           !buffer_.GetLineAt(cursor_.row_).empty()) {
            realstart--;
        }
        window_.SetCursor(buffer_,Position{cursor_.row_,realstart},false);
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
    if (recorded_action.empty()) {
        isReplaying = true;
        Replay_Count = 1;
        isRecording = false;
        recorded_action.clear();
        return;
    }
    isReplaying = true;
    if(InsertMode == ActionKind::OpenNext||InsertMode == ActionKind::OpenPrev){
        for(size_t i = 1; i < count; i++){
            Execute(EditorAction{InsertMode, std::nullopt, Count{1}});
            for(auto k : recorded_action) HandleInsert(k);
        }
    }
    else {
        for(size_t i = 1; i < count; i++){
            for(auto k : recorded_action) HandleInsert(k);
        }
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
        if(isRecording) MultipleExecute(Replay_Count);
        LeaveInsert();
        return;
    }
    if(isRecording && !isReplaying) recorded_action.push_back(key);
    if(key.code_ == KeyCode::Enter){
        buffer_.SplitLine(cursor_.row_, cursor_.column_);
        Position newcursor_{cursor_.row_ + 1, 0uLL};
        window_.SetCursor(buffer_, newcursor_, true, !isReplaying);
        return;
    }
    if(key.code_ == KeyCode::Delete){
        if(cursor_.column_ < buffer_.GetLineAt(cursor_.row_).size()) {
            buffer_.EraseCharacter(cursor_.row_, cursor_.column_);
            window_.SetCursor(buffer_, cursor_, true, !isReplaying);
        }
        return;
    }
    if(key.code_ == KeyCode::Backspace){
        if(cursor_.column_ == 0){
            if(cursor_.row_ == 0) return;
            else{
                Position newcurosr_{cursor_.row_ - 1, buffer_.GetLineAt(cursor_.row_ - 1).size()};
                window_.SetCursor(buffer_, newcurosr_,true,!isReplaying);
                buffer_.JoinLine(cursor_.row_-1);
                return;
            }
        }
        buffer_.EraseCharacter(cursor_.row_, cursor_.column_ - 1);
        Position newcurosr_{cursor_.row_, cursor_.column_ - 1};
        window_.SetCursor(buffer_, newcurosr_, true, !isReplaying);
        return;
    }
    if(IsPrintable(key.value_)||key.value_ == '\t'){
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
    window_.SetCursor(buffer_, position,true, !isReplaying);
    if(count > 1) Replay_Count = count;
}

void Editor::LeaveInsert() {
    //从插入位置回到Normal模式的字符位置:不在行首时先左移一列,再限制光标范围
    mode_ = Mode::Normal;
    Position cursor_ = window_.GetCursor();
    if(cursor_.column_ == 0) return;
    Position newposition_{cursor_.row_,cursor_.column_ - 1};
    window_.SetCursor(buffer_, newposition_,false);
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
        case MotionKind::MatchPair:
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

    //处理 d 自动转换为 linewise。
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

};
void Editor::ExecuteChange(const TextRange& range){

};
void Editor::ExecuteYank(const TextRange& range){

};
void Editor::ExecuteShift(const TextRange& range, bool right){

};

} // namespace sjtu
