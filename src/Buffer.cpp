#include <fstream>

#include "Buffer.hpp"
#include "Types.hpp"
namespace sjtu {

Buffer::Buffer(const std::filesystem::path& path){
    //从path指向的文件构造Buffer,你需要打开文件并且把文件内容填充进Buffer,并正确初始化一些状态.
    //注意path可能为空的边界情况
    if(path.empty()) {
        path_ = "";
        lines_.push_back("");
        return;
    }
    path_ = path;
    std::ifstream buffer(path);
    if(buffer.peek() == std::char_traits<char>::eof()) lines_.push_back("");
    else{
        std::string line;
        while(std::getline(buffer,line)){
            lines_.push_back(line);
        }
    }
    buffer.close();
}

Buffer::Buffer(std::vector<std::string> lines, std::filesystem::path path) {
    //新建文件?还是把老的文件底下加几行？
    if(path.empty()) path = "";
    else path_ = path;
    if(lines.empty()) lines_.push_back("");
    else{
        for(const auto& line:lines){
            lines_.push_back(line);
        }
    }
}

std::size_t Buffer::GetLineCount() const {
    //返回文件行数
    return lines_.size();
}

const std::string& Buffer::GetLineAt(std::size_t row) const {
    //返回第row行的内容
    return lines_[row];
}


std::string Buffer::GetDisplayName() const {
    //返回文件名,若是新文件,返回"[No Name]"
    if(std::filesystem::exists(path_) && std::filesystem::is_regular_file(path_))  return path_.filename().string();
    return "[No Name]";
    
}

bool Buffer::IsModified() const {
    //返回文件和上次保存比起来是否被修改过
    //未处理文件被删除情况
    return modified_;
}

void Buffer::InsertCharacter(std::size_t row, std::size_t column, char value) {
    //在第row行第col列插入一个value, 注意越界检查
    if(row >= GetLineCount()) return;
    if (column > lines_[row].size()) return;
    lines_[row].insert(lines_[row].begin()+column,value);
    modified_ = true;
}

void Buffer::EraseCharacter(std::size_t row, std::size_t column) {
   //在第row行第col列删除一个value
    if(row >= GetLineCount()) return;
    if (column >= lines_[row].size()) return;
    lines_[row].erase(lines_[row].begin()+column);
    modified_ = true;
}

void Buffer::SplitLine(std::size_t row, std::size_t column) {
    //在第row行第col列分割,即在此处敲了回车键
    //注：此处分割人为规定第col列不会留在原处
    if(row >= GetLineCount()) return;
    if (column > lines_[row].size()) return;
    std::string tail = lines_[row].substr(column);
    lines_[row].erase(column);
    lines_.insert(lines_.begin()+row+1, tail);
    modified_ = true;
}

void Buffer::JoinLine(std::size_t row) {
   //把第row + 1行合并进第row行
    if(row+2 > GetLineCount()) return;
    std::string tail = lines_[row+1];
    lines_.erase(lines_.begin()+row+1);
    lines_[row] = lines_[row]+tail;
    modified_ = true;
}
size_t Buffer::Find(std::size_t row,std::size_t column, bool IsBlank){
    //寻找从row的col开始的第一个空白或非空白字符的列号，空行统一返回0
    if(GetLineAt(row).empty()) return 0; 
    if(column >= GetLineAt(row).size()) return GetLineAt(row).size();
    size_t first = column;
    if(IsBlank){
        for(;first < GetLineAt(row).size();first++){
            if(GetLineAt(row)[first] == ' ' || GetLineAt(row)[first] == '\t') break;
        }
    }
    else{
        for(;first < GetLineAt(row).size();first++){
            if(GetLineAt(row)[first] != ' '|| GetLineAt(row)[first] == '\t') break;
        }
    }
    return first;
}
void Buffer::Save() {
   //把文件内容保存, 直接调用WriteTo方法
    WriteTo(path_);
    modified_ = false;
}

void Buffer::SaveAs(const std::filesystem::path& path) {
    WriteTo(path);
    path_ = path;
    modified_ = false;
}

void Buffer::WriteTo(const std::filesystem::path& path) const {
   //实际将缓冲区中的内容写入path指向的文件中
    std::ofstream output(path, std::ios::out|std::ios::trunc);
    if(!output){
        throw std::runtime_error("无法打开文件");
    }
    if(lines_.size() == 1 && lines_[0].empty()) return;
    for (size_t i = 0; i < lines_.size(); ++i) {
        output << lines_[i] <<'\n';
    }
    output.close();
}
std::string Buffer::GetText(const TextRange& range) const{
    if (range.empty_ || lines_.empty() || range.start_.row_ >= lines_.size() || range.end_.row_ >= lines_.size() || range.start_.row_ > range.end_.row_) {
        return "";
    }
    // Linewise 寄存器按完整行保存，每行后面带换行符
    if (range.type_ == RangeType::Linewise) {
        std::string result;
        for (size_t row = range.start_.row_; row <= range.end_.row_;++row) {
            result += lines_[row];
            result.push_back('\n');
        }
        return result;
    }
    const size_t start_row = range.start_.row_;
    const size_t end_row = range.end_.row_;

    size_t start_column = std::min(range.start_.column_, lines_[start_row].size());
    size_t finish_column = std::min(range.end_.column_, lines_[end_row].size());

    // exclusive 不移动 finish；inclusive 把 finish 移到终点字符之后
    if (range.type_ == RangeType::CharacterwiseInclusive ) {
        finish_column = std::min(finish_column + 1, lines_[end_row].size());
    }

    if (start_row == end_row) {
        if (finish_column <= start_column) {
            return "";
        }
        return lines_[start_row].substr(start_column,finish_column - start_column);
    }

    std::string result = lines_[start_row].substr(start_column);
    result.push_back('\n');
    for (size_t row = start_row + 1;row < end_row;++row) {
        result += lines_[row];
        result.push_back('\n');
    }
    result += lines_[end_row].substr(0, finish_column);
    return result;
};
void Buffer::EraseRange(const TextRange& range){
    if (range.empty_ || lines_.empty() || range.start_.row_ >= lines_.size() || range.end_.row_ >= lines_.size() || range.start_.row_ > range.end_.row_) {
        return;
    }

    if (range.type_ == RangeType::Linewise) {
        lines_.erase(lines_.begin() + range.start_.row_, lines_.begin() + range.end_.row_ + 1);

        // Buffer 至少保留一行。
        if (lines_.empty()) {
            lines_.push_back("");
        }
        modified_ = true;
        return;
    }

    const size_t start_row = range.start_.row_;
    const size_t end_row = range.end_.row_;

    const size_t start_column = std::min(range.start_.column_, lines_[start_row].size());

    size_t finish_column = std::min(range.end_.column_, lines_[end_row].size());
    //划定删除范围
    if (range.type_ == RangeType::CharacterwiseInclusive && finish_column < lines_[end_row].size()) {
        ++finish_column;
    }

    if (start_row == end_row) {
        if (finish_column <= start_column) {
            return;
        }
        lines_[start_row].erase(start_column, finish_column - start_column);
        modified_ = true;
        return;
    }

    // 删除跨行范围后，把起始行前缀和结束行后缀接起来
    const std::string prefix = lines_[start_row].substr(0, start_column);
    const std::string suffix = lines_[end_row].substr(finish_column);

    lines_[start_row] = prefix + suffix;

    // 移除 start_row 后到 end_row 这一段行
    lines_.erase(lines_.begin() + start_row + 1, lines_.begin() + end_row + 1);
    modified_ = true;
};

void Buffer::ReplaceLineRange(size_t first, size_t last,std::vector<std::string> replacement){
     // 保证 Buffer 至少有一行
    if (lines_.empty()) {
        lines_.push_back("");
    }
    if (first >= lines_.size()) {
        return;
    }
    last = std::min(last, lines_.size() - 1);
    if (last < first) {
        return;
    }
    // 内容相同不算修改
    const std::vector<std::string> current(lines_.begin() + first, lines_.begin() + last + 1);
    if (current == replacement) {
        return;
    }
    lines_.erase(lines_.begin() + first, lines_.begin() + last + 1);

    lines_.insert(lines_.begin() + first, replacement.begin(), replacement.end());

    if (lines_.empty()) {
        lines_.push_back("");
    }
    modified_ = true;
};

} // namespace sjtu
