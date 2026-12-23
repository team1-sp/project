// The Input Map and the translation of keys into input actions (US-5.1; srs.fr.5.1, 5.2, 5.24 to
// 5.26, 5.28).
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "engine/core/input_actions.hpp"
#include "engine/core/input_map.hpp"
#include "engine/core/keys.hpp"

using engine::InputAction;
using engine::InputMap;
using engine::InputTransition;
using engine::Key;
using engine::KeyEvent;
using engine::KeyTranslator;

namespace {

std::vector<InputTransition> translate(KeyTranslator& translator, std::vector<KeyEvent> events) {
    std::vector<InputTransition> transitions;
    for (const KeyEvent event : events) {
        translator.translate(event, transitions);
    }
    return transitions;
}

} // namespace

// srs.fr.5.2, 5.28: a new project's map has the five actions with W/Up Arrow, S/Down Arrow,
// A/Left Arrow, D/Right Arrow and E.
TEST(InputMap, Defaults_HaveTheFiveActionsAndTheirDefaultKeys) {
    const InputMap map = InputMap::defaults();

    for (const InputAction action :
         {InputAction::MoveUp, InputAction::MoveDown, InputAction::MoveLeft, InputAction::MoveRight,
          InputAction::Interact}) {
        EXPECT_TRUE(map.hasAction(action)) << engine::inputActionName(action);
    }
    const auto keys = [&map](InputAction action) {
        const auto bound = map.keysOf(action);
        return std::vector<Key>(bound.begin(), bound.end());
    };
    EXPECT_EQ(keys(InputAction::MoveUp), (std::vector<Key>{Key::W, Key::Up}));
    EXPECT_EQ(keys(InputAction::MoveDown), (std::vector<Key>{Key::S, Key::Down}));
    EXPECT_EQ(keys(InputAction::MoveLeft), (std::vector<Key>{Key::A, Key::Left}));
    EXPECT_EQ(keys(InputAction::MoveRight), (std::vector<Key>{Key::D, Key::Right}));
    EXPECT_EQ(keys(InputAction::Interact), (std::vector<Key>{Key::E}));
}

TEST(InputMap, KeyNames_AreTheNamesTheInputTabShows) {
    EXPECT_EQ(std::string(engine::keyName(Key::W)), "W");
    EXPECT_EQ(std::string(engine::keyName(Key::Digit0)), "0");
    EXPECT_EQ(std::string(engine::keyName(Key::Up)), "Up Arrow");
    EXPECT_EQ(std::string(engine::keyName(Key::RightAlt)), "Right Alt");
}

// srs.fr.5.1: a key bound to an action gives that action's transitions; an unbound key nothing.
TEST(KeyTranslator, BoundKey_GivesItsActionsTransitions) {
    KeyTranslator translator;

    EXPECT_EQ(translate(translator, {{Key::E, true}, {Key::Q, true}, {Key::E, false}}),
              (std::vector<InputTransition>{{InputAction::Interact, true},
                                            {InputAction::Interact, false}}));
}

// srs.fr.5.24: operating-system key repeat gives no transition.
TEST(KeyTranslator, KeyRepeat_GivesNoTransition) {
    KeyTranslator translator;

    EXPECT_EQ(
        translate(translator, {{Key::D, true}, {Key::D, true}, {Key::D, false}, {Key::D, false}}),
        (std::vector<InputTransition>{{InputAction::MoveRight, true},
                                      {InputAction::MoveRight, false}}));
}

// srs.fr.5.25: an action is held while any of its keys is held: down with the first key down, up
// with the last key up.
TEST(KeyTranslator, ActionWithTwoKeys_IsHeldWhileEitherIsHeld) {
    KeyTranslator translator;

    EXPECT_EQ(translate(translator, {{Key::W, true}, {Key::Up, true}, {Key::W, false}}),
              (std::vector<InputTransition>{{InputAction::MoveUp, true}}));
    EXPECT_EQ(translate(translator, {{Key::Up, false}}),
              (std::vector<InputTransition>{{InputAction::MoveUp, false}}));
}

// srs.fr.5.25: a key bound to several actions gives a transition for each, in action order.
TEST(KeyTranslator, KeyBoundToSeveralActions_GivesTransitionsForEach) {
    InputMap map;
    map.bind(InputAction::Interact, Key::Space);
    map.bind(InputAction::MoveUp, Key::Space);
    KeyTranslator translator(map);

    EXPECT_EQ(
        translate(translator, {{Key::Space, true}}),
        (std::vector<InputTransition>{{InputAction::MoveUp, true}, {InputAction::Interact, true}}));
}

// srs.fr.5.26: an action the map lacks never fires.
TEST(KeyTranslator, RemovedAction_NeverFires) {
    InputMap map = InputMap::defaults();
    map.removeAction(InputAction::MoveUp);
    KeyTranslator translator(map);

    EXPECT_FALSE(map.hasAction(InputAction::MoveUp));
    EXPECT_TRUE(map.keysOf(InputAction::MoveUp).empty());
    EXPECT_TRUE(translate(translator, {{Key::W, true}, {Key::Up, true}}).empty());
}

// A new run starts with every key up and no action held.
TEST(KeyTranslator, Reset_ForgetsTheKeysHeld) {
    KeyTranslator translator;
    (void)translate(translator, {{Key::A, true}});

    translator.reset();

    EXPECT_EQ(translate(translator, {{Key::A, true}}),
              (std::vector<InputTransition>{{InputAction::MoveLeft, true}}));
}

// srs.fr.5.8: losing the keyboard gives a focus-lost marker and no up transitions; keys that
// change until it is back give nothing.
TEST(KeyTranslator, StopListening_GivesOneMarkerAndNoTransitionsUntilListen) {
    KeyTranslator translator;
    (void)translate(translator, {{Key::A, true}});
    std::vector<InputTransition> lost;

    translator.stopListening(lost);
    translator.stopListening(lost);

    EXPECT_EQ(lost, (std::vector<InputTransition>{InputTransition::focusLostMarker()}));
    EXPECT_TRUE(translate(translator, {{Key::A, false}, {Key::E, true}, {Key::E, false}}).empty());
    translator.listen();
    EXPECT_EQ(translate(translator, {{Key::A, true}, {Key::A, false}}),
              (std::vector<InputTransition>{{InputAction::MoveLeft, true},
                                            {InputAction::MoveLeft, false}}));
}

// srs.fr.5.9: a key that is down when the keyboard comes back is ignored until it goes up,
// whether it went down before the loss or during it. Another key of the same action counts.
TEST(KeyTranslator, KeyDownWhenTheKeyboardReturns_IsIgnoredUntilItGoesUp) {
    KeyTranslator translator;
    std::vector<InputTransition> lost;
    (void)translate(translator, {{Key::A, true}});
    translator.stopListening(lost);
    (void)translate(translator, {{Key::E, true}});
    translator.listen();

    EXPECT_TRUE(translate(translator, {{Key::A, true}, {Key::E, true}}).empty()); // key repeat
    EXPECT_EQ(translate(translator, {{Key::Left, true}, {Key::A, false}, {Key::Left, false}}),
              (std::vector<InputTransition>{{InputAction::MoveLeft, true},
                                            {InputAction::MoveLeft, false}}));
    EXPECT_EQ(translate(translator, {{Key::E, false}, {Key::E, true}}),
              (std::vector<InputTransition>{{InputAction::Interact, true}}));
}
