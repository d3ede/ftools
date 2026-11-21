#include "calculator.hpp"
#include <cassert>
#include <iostream>
using namespace ftools;
int main() {
    auto value=[](std::string_view expression,double expected) {auto result=calculate(expression);assert(result.error==CalculationError::None);assert(std::abs(result.value-expected)<1e-9*std::max(1.,std::abs(expected)));};
    value("",0);value("2+3*4",14);value("(2+3)*4",20);value("2(3+4)",14);value("(2+3)(4-1)",15);
    value("-2*-3",6);value("1 - -2",3);value(".5+1.25",1.75);value("1e3/2",500);
    value("10%",.1);value("200+10%",220);value("200-10%",180);value("200*10%",20);value("200/10%",2000);
    value("200+(10+5)%",230);value("200+10%*2",240);value("10%+20%",.3);value("10%/20%",.5);
    assert(calculate("1/0").error==CalculationError::DivisionByZero);
    assert(calculate("1/(2-2)").error==CalculationError::DivisionByZero);
    for(auto text:{"2+","()","(2","2)","1..2","1e+","nan","1 2","x","2/**3"}) assert(calculate(text).error==CalculationError::Expression);
    assert(calculate("1e999").error==CalculationError::Range);assert(calculate("1e308*2").error==CalculationError::Range);
    assert(calculate(std::string(513,'1')).error==CalculationError::Limit);
    assert(calculate(std::string(40,'(')+"1"+std::string(40,')')).error==CalculationError::Limit);
    assert(calculationNumber(-0.)=="0");
    assert(calculationNumber(.1+.2)=="0.3");assert(calculationNumber(123456789012345.)=="123456789012345");
    assert(formatCalculation("2222222")=="2\u00a0222\u00a0222");
    assert(formatCalculation("(-1234567.890123+1000)*10% =")=="(-1\u00a0234\u00a0567.890123+1\u00a0000)*10% =");
    assert(formatCalculation(".123456+1234.56e-1234+1234E+5678")==".123456+1\u00a0234.56e-1234+1\u00a0234E+5678");
    Calculator c;assert(c.insert("12+3") && c.equals() && c.expression()=="15" && c.previous=="12+3 =");
    assert(c.insert("*2") && c.equals() && c.expression()=="30");
    assert(c.insert("7") && c.expression()=="7");c.backspace();assert(c.expression().empty());
    assert(c.insert("12345"));c.selectionStart=1;c.selectionEnd=4;c.backspace();assert(c.expression()=="15");
    c.clear();c.insert("123");c.selectionStart=c.selectionEnd=0;
    assert(c.insert("+") && c.expression()=="123+");
    c.selectionStart=c.selectionEnd=0;c.backspace();assert(c.expression()=="123");
    c.clear();c.insert("4564");
    for(auto op:{"+","-","*","*","/"}) {c.insert(op);assert(c.expression()==std::string("4564")+op);}
    c.insert("2");assert(c.equals() && c.expression()=="2282");
    c.clear();c.insert("12 + ");c.insert("*");assert(c.expression()=="12 *");
    c.clear();c.insert("12+34");c.cursor=c.selectionStart=c.selectionEnd=3;
    c.insert("*");assert(c.expression()=="12*34");
    c.clear();assert(c.expression().empty() && c.previous.empty());
    assert(c.insert(std::string(512,'1')));assert(!c.insert("2") && c.expression().size()==512);
    std::cout<<"Calculator arithmetic, precedence, percent, invalid input, bounds and editing passed\n";
}
