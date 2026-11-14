#pragma once
#include <array>
namespace ftools {
class MovementKeys {
    enum class Owner { None, Game, Ui };
    std::array<Owner,5> owners_{};
    static int index(unsigned key) {
        switch(key) {case 'W':return 0;case 'A':return 1;case 'S':return 2;case 'D':return 3;case ' ':return 4;default:return -1;}
    }
public:
    static bool contains(unsigned key) {return index(key)>=0;}
    bool press(unsigned key,bool capture) {
        const int i=index(key); if(i<0)return capture;
        if(owners_[i]==Owner::None)owners_[i]=capture ? Owner::Ui : Owner::Game;
        return owners_[i]==Owner::Ui;
    }
    bool release(unsigned key) {
        const int i=index(key);if(i<0)return false;
        const bool capture=owners_[i]==Owner::Ui;owners_[i]=Owner::None;return capture;
    }
    void reset(){owners_.fill(Owner::None);}
};
}
