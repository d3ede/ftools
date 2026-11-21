#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <deque>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

namespace ftools {
enum class CalculationError { None, Expression, DivisionByZero, Range, Limit };
struct Calculation { double value=0; CalculationError error=CalculationError::None; };
inline constexpr std::size_t CalculationLimit=512;
inline bool calculationDigit(char c) {return c>='0' && c<='9';}
inline bool calculationOperator(char c) {return c=='+' || c=='-' || c=='*' || c=='/';}
inline std::size_t precedingCalculationOperator(std::string_view text,std::size_t at) {
    auto start=at;
    while(at>0) {
        auto previous=at;
        while(previous>0 && (text[previous-1]==' ' || text[previous-1]=='\t')) --previous;
        if(previous==0 || !calculationOperator(text[previous-1])) break;
        start=at=previous-1;
    }
    return start;
}

inline Calculation calculate(std::string_view input) {
    if(input.size()>CalculationLimit) return {0,CalculationError::Limit};
    struct Parser {
        struct Value { double number=0; bool percent=false; };
        std::string_view text;std::size_t at=0;CalculationError error=CalculationError::None;
        char peek() {while(at<text.size() && (text[at]==' ' || text[at]=='\t')) ++at;return at<text.size() ? text[at] : '\0';}
        Value checked(Value value) {if(error==CalculationError::None && !std::isfinite(value.number)) error=CalculationError::Range;return value;}
        Value expression(unsigned depth=0) {
            auto left=term(depth);
            for(char op=peek();error==CalculationError::None && (op=='+' || op=='-');op=peek()) {
                ++at;auto right=term(depth);
                const double amount=right.percent && !left.percent ? left.number*right.number : right.number;
                left=checked({left.number+(op=='+' ? amount : -amount),left.percent && right.percent});
            }
            return left;
        }
        Value term(unsigned depth) {
            auto left=factor(depth);
            for(char op=peek();error==CalculationError::None && (op=='*' || op=='/' || op=='(');op=peek()) {
                if(op!='(') ++at;
                const auto right=factor(depth);
                if(op=='/' && right.number==0 && error==CalculationError::None) {error=CalculationError::DivisionByZero;return {};}
                left=checked({op=='/' ? left.number/right.number : left.number*right.number,
                    op=='/' ? left.percent && !right.percent : left.percent || right.percent});
            }
            return left;
        }
        Value factor(unsigned depth) {
            if(depth>=32) {error=CalculationError::Limit;return {};}
            auto c=peek();Value value;
            if(c=='+' || c=='-') {++at;value=factor(depth+1);if(c=='-')value.number=-value.number;return value;}
            if(c=='(') {
                ++at;value=expression(depth+1);
                if(error!=CalculationError::None) return {};
                if(peek()!=')') {error=CalculationError::Expression;return {};}
                ++at;
            } else {
                const auto start=at;unsigned digits=0;
                while(at<text.size() && calculationDigit(text[at])) {++at;++digits;}
                if(at<text.size() && text[at]=='.') {++at;while(at<text.size() && calculationDigit(text[at])) {++at;++digits;}}
                if(!digits) {error=CalculationError::Expression;return {};}
                if(at<text.size() && (text[at]=='e' || text[at]=='E')) {
                    ++at;if(at<text.size() && (text[at]=='+' || text[at]=='-')) ++at;
                    const auto exponent=at;while(at<text.size() && calculationDigit(text[at])) ++at;
                    if(at==exponent) {error=CalculationError::Expression;return {};}
                }
                const auto parsed=std::from_chars(text.data()+start,text.data()+at,value.number,std::chars_format::general);
                if(parsed.ec==std::errc::result_out_of_range) error=CalculationError::Range;
                else if(parsed.ec!=std::errc{} || parsed.ptr!=text.data()+at) error=CalculationError::Expression;
            }
            while(error==CalculationError::None && peek()=='%') {++at;value.number/=100;value.percent=true;}
            return checked(value);
        }
    } parser{input};
    if(parser.peek()=='\0') return {};
    const auto result=parser.expression();
    if(parser.error==CalculationError::None && parser.peek()!='\0') parser.error=CalculationError::Expression;
    return {parser.error==CalculationError::None ? result.number : 0,parser.error};
}
inline std::string calculationNumber(double value) {
    if(value==0) return "0"; // includes negative zero
    std::array<char,64> text{};
    const auto result=std::to_chars(text.data(),text.data()+text.size(),value,std::chars_format::general,std::numeric_limits<double>::digits10);
    return result.ec==std::errc{} ? std::string(text.data(),result.ptr) : std::string{};
}
inline constexpr std::string_view CalculationSeparator="\xc2\xa0";
inline std::string formatCalculation(std::string_view expression) {
    std::string display;
    display.reserve(expression.size());
    for(std::size_t at=0;at<expression.size();) {
        const auto integerStart=at;
        while(at<expression.size() && calculationDigit(expression[at])) ++at;
        const auto integerEnd=at;
        for(auto i=integerStart;i<integerEnd;++i) {
            if(i>integerStart && (integerEnd-i)%3==0) display+=CalculationSeparator;
            display+=expression[i];
        }

        if(at<expression.size() && expression[at]=='.') {
            ++at;
            while(at<expression.size() && calculationDigit(expression[at])) ++at;
        }
        if(at<expression.size() && (expression[at]=='e' || expression[at]=='E')) {
            ++at;
            if(at<expression.size() && (expression[at]=='+' || expression[at]=='-')) ++at;
            while(at<expression.size() && calculationDigit(expression[at])) ++at;
        }
        if(at==integerEnd && at<expression.size()) ++at;
        display+=expression.substr(integerEnd,at-integerEnd);
    }
    return display;
}
struct Calculator {
    std::string input;
    std::string previous;
    CalculationError error=CalculationError::None;
    int cursor=0,selectionStart=0,selectionEnd=0;
    bool focus=false,placeCursor=false,evaluated=false,keyboardEquals=false;
    std::string_view expression() const {return input;}
    void edited() {error=CalculationError::None;evaluated=false;}
    void clear() {*this=Calculator{};focus=placeCursor=true;}
    bool insert(std::string_view token) {
        if(evaluated && !token.empty() && (calculationDigit(token[0]) || token[0]=='.' || token[0]=='(')) {
            input.clear();cursor=selectionStart=selectionEnd=0;
        }
        edited();
        auto next=input;
        const bool selected=selectionStart!=selectionEnd;
        auto start=static_cast<std::size_t>(std::clamp(selected ? std::min(selectionStart,selectionEnd) : cursor,0,static_cast<int>(next.size())));
        const auto end=static_cast<std::size_t>(std::clamp(selected ? std::max(selectionStart,selectionEnd) : cursor,0,static_cast<int>(next.size())));
        if(token.size()==1 && calculationOperator(token[0])) start=precedingCalculationOperator(next,start);
        next.replace(start,end-start,token);
        if(next.size()>CalculationLimit) {error=CalculationError::Limit;return false;}
        if(next!=input) {
            input=std::move(next);
            undo.clear();redo.clear();
        }
        cursor=selectionStart=selectionEnd=static_cast<int>(start+token.size());focus=placeCursor=true;return true;
    }
    void backspace() {
        if(selectionStart==selectionEnd) {selectionStart=std::max(0,cursor-1);selectionEnd=cursor;}
        insert({});
    }
    bool equals() {
        const auto result=calculate(expression());error=result.error;
        if(error!=CalculationError::None) {focus=true;return false;}
        previous=std::string(expression())+" =";
        input=calculationNumber(result.value);
        undo.clear();redo.clear();
        cursor=selectionStart=selectionEnd=static_cast<int>(input.size());focus=placeCursor=evaluated=true;return true;
    }
    void keyboardEdit(std::string next) {
        if(next!=input) {
            remember(undo);
            input=std::move(next);
            redo.clear();
        }
        edited();
    }
    bool restoreEdit(bool forward) {
        auto& history=forward ? redo : undo;
        if(history.empty()) return false;
        remember(forward ? undo : redo);
        auto edit=std::move(history.back());
        history.pop_back();
        input=std::move(edit.text);
        cursor=selectionStart=selectionEnd=edit.cursor;
        edited();
        return true;
    }
private:
    // ImGui records display rewrites as separate undo steps, so keep keyboard history in raw coordinates.
    struct Edit {std::string text; int cursor;};
    std::deque<Edit> undo,redo;
    void remember(std::deque<Edit>& history) {
        if(history.size()==99) history.pop_front();
        history.push_back({input,cursor});
    }
};
}
