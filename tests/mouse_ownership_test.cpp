#include "mouse_ownership.hpp"
#include "movement_keys.hpp"
#include <cassert>
#include <iostream>
int main() {
    ftools::MovementKeys movement;
    for(unsigned key:{'W','A','S','D',' '}) {
        assert(ftools::MovementKeys::contains(key));
        assert(!movement.press(key,false));
        assert(!movement.press(key,true)); // opening a text field cannot steal a held game key
        assert(!movement.release(key));
        assert(movement.press(key,true));
        assert(movement.press(key,false)); // closing a field cannot leak its repeated key into movement
        assert(movement.release(key));
        assert(!movement.release(key));
    }
    assert(!ftools::MovementKeys::contains('E'));
    movement.press('W',true);movement.reset();assert(!movement.release('W'));
    ftools::MouseOwnership mouse;
    assert(!mouse.pointer(false) && mouse.pointer(true));
    assert(mouse.press(1,true) && mouse.captured());
    assert(mouse.pointer(false)); // UI drag keeps ownership outside its hit box.
    assert(mouse.release(1) && !mouse.captured());
    assert(!mouse.pointer(false));
    assert(!mouse.press(1,false));
    assert(!mouse.pointer(true)); // Crossing an arrow cannot steal a game drag.
    assert(!mouse.press(2,true) && !mouse.release(1));
    assert(!mouse.pointer(true) && !mouse.release(2));
    assert(mouse.pointer(true));
    assert(mouse.press(1,true) && mouse.press(2,false));
    assert(mouse.release(1) && mouse.captured());
    assert(mouse.release(2) && !mouse.captured());
    assert(!mouse.release(1)); // A press before attachment still reaches the game.
    assert(mouse.press(1,true)); mouse.reset();
    assert(!mouse.captured() && !mouse.release(1) && mouse.pointer(true));
    std::cout<<"UI/game press ownership, boundary crossing, releases and focus reset passed\n";
}
