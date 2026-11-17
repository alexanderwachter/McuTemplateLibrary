/*
 * fsm: the state machine itself and its dispatch.
 * The contract lives in <mtl/StateMachine.hpp>
 *
 * Copyright (c) 2026 Alexander Wachter
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <mtl/statemachine/internal/Checks.hpp>
#include <mtl/statemachine/internal/Contexts.hpp>
#include <mtl/statemachine/internal/Guards.hpp>
#include <mtl/statemachine/internal/InjectedObservers.hpp>
#include <mtl/statemachine/internal/Submachines.hpp>
#include <mtl/statemachine/internal/Visit.hpp>
#include <mtl/statemachine/Table.hpp>
#include <mtl/statemachine/Transition.hpp>
#include <mtl/TypelistAlgorithms.hpp>
#include <mtl/Typelist.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace fsm {

template<concepts::transition_table TRANSITION_TABLE, concepts::observer... OBSERVERs>
class StateMachine {
    // drives the child machines and takes their emitted events, for
    // their parent
    template<mtl::concepts::typelist, mtl::concepts::typelist>
    friend class internal::Submachines;
    // a composite state's alternative leaves its child machine
    template<internal::composite, typename>
    friend class internal::StateWithSubmachine;

public:
    // --- the tables and states of the machine -------------------------------

    // The table as the user named it; a child machine's comes wrapped
    // in internal::nested
    using table = internal::plain_table_t<TRANSITION_TABLE>;

    // The table this machine runs: without the features no observer enables
    using enabled_table = typename internal::InjectedObservers<
        OBSERVERs...>::template table_with_enabled_features<TRANSITION_TABLE>;
    static_assert(!mtl::empty_v<typename enabled_table::states>,
                  "StateMachine: every entry of the table belongs to a disabled feature - a "
                  "submachine emptied this way is a feature itself: tag its composite state");

    using initial_state = mtl::front_t<typename enabled_table::states>;

    // 0 for a root, one more per composite state above this machine
    static constexpr std::size_t depth = internal::table_depth_v<TRANSITION_TABLE>;

    // --- construction -------------------------------------------------------

    explicit StateMachine(OBSERVERs&... observers)
        : observers_(observers...),
          current_(std::make_from_tuple<state_variant>(
              contexts_
                  .template initialArgumentsOf<initial_state, alternative_t<initial_state>>()))
    {
        enterInitialState();
    }

    // A child machine, built by its parent with the contexts it inherits
    // and started at FIRST: the sub-table's initial state, or the one
    // its composite state names. FROM: the parent's state the composite
    // was entered from, mtl::nil_type where the parent does not know it
    // as a type
    template<concepts::state FIRST, concepts::state FROM, mtl::concepts::typelist PARENT_DECLARED,
             mtl::concepts::typelist PARENT_INHERITED>
    StateMachine(std::type_identity<FIRST>, std::type_identity<FROM>,
                 internal::MachineContexts<PARENT_DECLARED, PARENT_INHERITED>& parent_contexts,
                 internal::InjectedObservers<OBSERVERs...> const& observers)
        : contexts_(parent_contexts), observers_(observers),
          current_(std::make_from_tuple<state_variant>(
              contexts_.template initialArgumentsOf<FIRST, alternative_t<FIRST>>()))
    {
        enterInitialState<FIRST, FROM>();
    }

    // Observers may keep the machine's address beyond a hook
    StateMachine(StateMachine const&)            = delete;
    StateMachine& operator=(StateMachine const&) = delete;

    // --- events -------------------------------------------------------------

    // True when the event was handled: by a transition of this table or
    // by a submachine
    template<concepts::event EVENT>
    bool process(EVENT const& event)
    {
        return processWithReaction(event) != reaction::none;
    }

    // --- what the machine is in ---------------------------------------------

    template<concepts::state STATE>
    [[nodiscard]] bool is() const
    {
        return std::holds_alternative<alternative_t<STATE>>(current_);
    }

    // Does the machine rest in a state the table marks final<>?
    [[nodiscard]] bool isFinished() const
    {
        return [this]<typename... FINALs>(mtl::typelist<FINALs...>) {
            return (is<FINALs>() || ...);
        }(final_states{});
    }

    // The active state object, nullptr if STATE is not active. The next
    // transition destroys it: do not keep the pointer
    template<concepts::state STATE>
    [[nodiscard]] STATE const* getIf() const
    {
        return std::get_if<alternative_t<STATE>>(&current_);
    }

    // The child machine of COMPOSITE while that state is active,
    // nullptr otherwise
    template<internal::composite COMPOSITE>
    [[nodiscard]] auto const* submachine() const
    {
        static_assert(submachines::template has_composite<COMPOSITE>,
                      "StateMachine::submachine: not a composite state of this table");
        auto const* composite = activeComposite<COMPOSITE>();
        return composite != nullptr ? &composite->child() : nullptr;
    }

    // The annotation element T of the active state, or of the active
    // sub-state at the one level carrying T; empty while none does
    template<concepts::annotation T>
    [[nodiscard]] std::optional<T> annotation() const
    {
        static_assert(annotation_in_table_v<table, T>,
                      "StateMachine::annotation: no state of the table carries this annotation");
        std::optional<T> result = annotationOfActiveState<T>();
        annotationOfActiveChild(result);
        return result;
    }

    template<concepts::context T>
    [[nodiscard]] T const& context() const
    {
        return contexts_.template context<T>();
    }

private:
    // --- the parts of the machine -------------------------------------------

    using TRANSITIONS  = enabled_table;
    using final_states = typename TRANSITIONS::final_states;
    using reaction     = internal::reaction;

    using injected_observers = internal::InjectedObservers<OBSERVERs...>;
    using injected           = typename injected_observers::observer_list;
    using contexts           = internal::machine_contexts_t<TRANSITION_TABLE, TRANSITIONS>;
    using guards             = internal::TransitionGuards<OBSERVERs...>;

    // The machine a composite state owns while active: of its
    // submachine's table, one level down, with the contexts it inherits
    template<internal::composite COMPOSITE>
    struct child_machine_of
        : std::type_identity<StateMachine<
              internal::nested<internal::submachine_t<COMPOSITE>, StateMachine::depth + 1,
                               typename contexts::template inherited_by<COMPOSITE>>,
              OBSERVERs...>> {};

    using composites     = mtl::filter_t<typename TRANSITIONS::states, internal::is_composite>;
    using child_machines = mtl::transform_t<composites, child_machine_of>;
    using submachines    = internal::Submachines<composites, child_machines>;

    // A state as the state variant holds it: itself, or - a composite
    // state - with its child machine behind it
    template<concepts::state STATE>
    using alternative_t = typename submachines::template alternative_t<STATE>;

    using state_variant = mtl::rebind_t<
        mtl::transform_t<typename TRANSITIONS::states, submachines::template alternative>,
        std::variant>;

    // --- an event arrives ---------------------------------------------------

    // The active composite state's child machine first, then this
    // machine's own table: one visit of the active state does both. A
    // local event (fsm::timeout) belongs to one level and does not
    // descend
    template<concepts::event EVENT>
    reaction processWithReaction(EVENT const& event)
    {
        beginProcessing();
        std::size_t const outcome = internal::visit(
            [this, &event](auto& state) -> std::size_t {
                using state_type = internal::plain_state_t<std::decay_t<decltype(state)>>;
                if constexpr (internal::composite<state_type> && !local_event_v<EVENT>) {
                    if (reaction const of_child = submachines::reactIn(
                            *this, state.child(), internal::passedDown(event));
                        of_child != reaction::none) {
                        return static_cast<std::size_t>(of_child);
                    }
                }
                return reactInThisTable<state_type>(state, event);
            },
            current_);
        reaction const result = completeWildcard(outcome, event);
        endProcessing();
        return result;
    }

    // This machine's own table alone: for the event a child's state emits
    template<concepts::event EVENT>
    reaction processInThisTable(EVENT const& event)
    {
        std::size_t const outcome = internal::visit(
            [this, &event](auto& state) -> std::size_t {
                using state_type = internal::plain_state_t<std::decay_t<decltype(state)>>;
                return reactInThisTable<state_type>(state, event);
            },
            current_);
        return completeWildcard(outcome, event);
    }

    // The active state's guarded alternatives in table order, then its
    // unguarded one; without that, the wildcards - never from a final
    // state. A wildcard is only picked here, where its guards see the
    // state left, and answered as exited_for_wildcard + its index
    template<concepts::state STATE, concepts::event EVENT>
    std::size_t reactInThisTable(alternative_t<STATE>& state, EVENT const& event)
    {
        using wildcards = wildcard_transitions_t<TRANSITIONS, EVENT>;
        using own       = exact_transitions_t<TRANSITIONS, STATE, EVENT>;
        using guarded   = mtl::filter_t<own, internal::is_guarded>;
        using unguarded = mtl::find_if_t<own, internal::is_unguarded>;
        if constexpr (!mtl::empty_v<guarded>) {
            if (reaction const fired = doFirstAllowedTransition<STATE>(guarded{}, state, event);
                fired != reaction::none) {
                return static_cast<std::size_t>(fired);
            }
        }
        if constexpr (!std::is_same_v<unguarded, mtl::nil_type>) {
            return static_cast<std::size_t>(doTransition<unguarded, STATE>(state, event));
        } else if constexpr (!mtl::empty_v<wildcards> && !mtl::has_a_v<final_states, STATE>) {
            return firstAllowedWildcard<STATE>(wildcards{}, state, event);
        } else {
            return static_cast<std::size_t>(reaction::none);
        }
    }

    // What the visit of the active state answered, as a reaction: a
    // wildcard's source is still to be left and its target entered
    template<concepts::event EVENT>
    reaction completeWildcard(std::size_t outcome, EVENT const& event)
    {
        using wildcards = wildcard_transitions_t<TRANSITIONS, EVENT>;
        if constexpr (!mtl::empty_v<wildcards>) {
            if (outcome >= StateMachine::exited_for_wildcard) {
                // the state left is still the current one: its index names it
                enterTargetStateOfWildcard(outcome - StateMachine::exited_for_wildcard,
                                           current_.index(), wildcards{}, event);
                return reaction::state_entered;
            }
        }
        return static_cast<reaction>(outcome);
    }

    // --- a transition of the active state -----------------------------------

    // The state reference dangles once a transition fired: the fold
    // stops there
    template<concepts::state STATE, concepts::transition... GUARDEDs, concepts::event EVENT>
    reaction doFirstAllowedTransition(mtl::typelist<GUARDEDs...>, alternative_t<STATE>& state,
                                      EVENT const& event)
    {
        reaction result = reaction::none;
        static_cast<void>(
            ((guards::template allow<GUARDEDs, STATE>(observers_, state, event) &&
              (result = doTransition<GUARDEDs, STATE>(state, event), true)) ||
             ...));
        return result;
    }

    template<concepts::transition TRANSITION, concepts::state STATE, concepts::event EVENT>
    reaction doTransition(alternative_t<STATE>& state, EVENT const& event)
    {
        using TO_STATE = typename TRANSITION::to;
        if constexpr (internal::is_internal_v<TRANSITION>) {
            static_assert(requires { state.handle(event); },
                          "internal transition: the state must provide handle(EVENT const&)");
            state.handle(event);
        } else if constexpr (internal::payload_constructible_v<TO_STATE, EVENT>) {
            changeState<STATE, TO_STATE>(state, event);
        } else {
            changeState<STATE, TO_STATE>(state);
        }
        notifyObservers<STATE, EVENT, TO_STATE>();
        enterSubmachine<TO_STATE, child_entered_from_t<STATE, TO_STATE>>();
        return internal::is_internal_v<TRANSITION> ? reaction::in_place : reaction::state_entered;
    }

    // Instantiated per (edge, event), for targets built from the event
    template<concepts::state OLD_STATE, concepts::state NEW_STATE, concepts::event EVENT>
    void changeState(alternative_t<OLD_STATE>& state, EVENT const& event)
    {
        std::size_t const inside = stateInside<OLD_STATE>(state);
        leaveState<OLD_STATE, left_for_t<OLD_STATE, NEW_STATE>,
                   child_left_for_t<OLD_STATE, NEW_STATE>>(state);
        emplaceNewState<NEW_STATE>(event);
        enterState<OLD_STATE, NEW_STATE>(inside);
    }

    // Instantiated once per edge, shared by every event triggering it
    template<concepts::state OLD_STATE, concepts::state NEW_STATE>
    void changeState(alternative_t<OLD_STATE>& state)
    {
        std::size_t const inside = stateInside<OLD_STATE>(state);
        leaveState<OLD_STATE, left_for_t<OLD_STATE, NEW_STATE>,
                   child_left_for_t<OLD_STATE, NEW_STATE>>(state);
        emplaceNewState<NEW_STATE>();
        enterState<OLD_STATE, NEW_STATE>(inside);
    }

    // --- an edge across a level boundary ------------------------------------
    // The hooks of an edge see what is active on its other side: a
    // composite state as within<COMPOSITE, STATE> - its child's initial
    // state when entered, the state inside when left - and a sub-state
    // entered or left with its composite sees the parent's state on the
    // other side of the composite's edge. Both sides of a boundary look
    // across it or neither does, so a value suppressed on one is
    // suppressed on the other: the child is shown the parent's state
    // only where that is none of its own states (a hook could not tell
    // the two apart), and a wildcard - its source known by index only -
    // looks across no boundary

    // Is the child of COMPOSITE shown STATE, on the other side of an
    // edge of COMPOSITE?
    template<concepts::state STATE, concepts::state COMPOSITE>
    struct shown_inside : std::false_type {};

    template<concepts::state STATE, internal::composite COMPOSITE>
    struct shown_inside<STATE, COMPOSITE>
        : std::bool_constant<!mtl::has_a_v<
              typename child_machine_of<COMPOSITE>::type::enabled_table::states, STATE>> {};

    // What OLD_STATE's exit hooks see as the state left for
    template<concepts::state OLD_STATE, concepts::state NEW_STATE>
    struct left_for : std::type_identity<NEW_STATE> {};

    template<concepts::state OLD_STATE, concepts::state NEW_STATE>
        requires shown_inside<OLD_STATE, NEW_STATE>::value
    struct left_for<OLD_STATE, NEW_STATE>
        : std::type_identity<within<
              NEW_STATE, internal::submachine_initial_t<
                             NEW_STATE, typename child_machine_of<NEW_STATE>::type::enabled_table>>> {
    };

    template<concepts::state OLD_STATE, concepts::state NEW_STATE>
    using left_for_t = typename left_for<OLD_STATE, NEW_STATE>::type;

    // What the state inside OLD_STATE is left for, and what the state
    // inside NEW_STATE is entered from
    template<concepts::state OLD_STATE, concepts::state NEW_STATE>
    using child_left_for_t =
        std::conditional_t<shown_inside<NEW_STATE, OLD_STATE>::value, NEW_STATE, mtl::nil_type>;

    template<concepts::state OLD_STATE, concepts::state NEW_STATE>
    using child_entered_from_t =
        std::conditional_t<shown_inside<OLD_STATE, NEW_STATE>::value, OLD_STATE, mtl::nil_type>;

    // The state active inside a composite state about to be left, by its
    // index in the child's states
    template<concepts::state STATE>
    [[nodiscard]] static std::size_t stateInside([[maybe_unused]] alternative_t<STATE> const& state)
    {
        if constexpr (internal::composite<STATE>) {
            return state.childStateIndex();
        } else {
            return 0;
        }
    }

    // --- a from<any_state> transition ---------------------------------------
    // The visit of the active state only picks the wildcard; one shared
    // body per (event, target) then leaves the state and enters the
    // target. Expanding whole edges per source measured kilobytes in a
    // machine with a handful of wildcard events, leaving inside the
    // visit 368 B on pd_drp. Only an observer with a hook of the edge
    // pays, with a switch on the state left

    // What the visitor of the active state answers: a reaction, or
    // exited_for_wildcard + the index of the wildcard to enter. One
    // value: the index through a captured local instead measured
    // +432 B on a 14-state machine (arm-zephyr-eabi GCC, -Os)
    static constexpr std::size_t exited_for_wildcard =
        static_cast<std::size_t>(reaction::state_entered) + 1;

    // The first wildcard whose guards allow it for STATE
    template<concepts::state STATE, concepts::transition... WILDCARDs, concepts::event EVENT>
    std::size_t firstAllowedWildcard(mtl::typelist<WILDCARDs...>, alternative_t<STATE> const& state,
                                     EVENT const& event)
    {
        std::size_t outcome = static_cast<std::size_t>(reaction::none);
        [&]<std::size_t... INDEXs>(std::index_sequence<INDEXs...>) {
            static_cast<void>(
                ((guards::template allow<WILDCARDs, STATE>(observers_, state, event) &&
                  (outcome = StateMachine::exited_for_wildcard + INDEXs, true)) ||
                 ...));
        }(std::index_sequence_for<WILDCARDs...>{});
        return outcome;
    }

    template<concepts::transition... WILDCARDs, concepts::event EVENT>
    void enterTargetStateOfWildcard(std::size_t wildcard, std::size_t state_left,
                                    mtl::typelist<WILDCARDs...>, EVENT const& event)
    {
        [&]<std::size_t... INDEXs>(std::index_sequence<INDEXs...>) {
            static_cast<void>(
                ((wildcard == INDEXs &&
                  (leaveActiveStateFor<wildcard_exit_target_t<typename WILDCARDs::to>>(),
                   enterStateAfterWildcard<typename WILDCARDs::to>(state_left, event),
                   true)) ||
                 ...));
        }(std::index_sequence_for<WILDCARDs...>{});
    }

    // The target the exit hooks see where the active state is left by a
    // visit - a wildcard's source, the child's state when its composite
    // is left: the real one where an observer's onExitFrom asks for it,
    // none otherwise - then every such leave of the machine shares one
    // body
    template<concepts::state TO>
    using wildcard_exit_target_t = std::conditional_t<
        injected_observers::template any_exit_hook_from<typename TRANSITIONS::states, TO,
                                                        StateMachine>,
        TO, mtl::nil_type>;

    // The exit hooks of the active state, one visit per target named
    template<concepts::state NEW_STATE>
    void leaveActiveStateFor()
    {
        internal::visit(
            [this](auto& state) {
                using state_type = internal::plain_state_t<std::decay_t<decltype(state)>>;
                leaveState<state_type, NEW_STATE>(state);
                return true;
            },
            current_);
    }

    template<concepts::state NEW_STATE, concepts::event EVENT>
    void enterStateAfterWildcard(std::size_t state_left, EVENT const& event)
    {
        if constexpr (internal::payload_constructible_v<NEW_STATE, EVENT>) {
            emplaceNewState<NEW_STATE>(event);
        } else {
            emplaceNewState<NEW_STATE>();
        }
        observers_.template deliverEnterHooksAfterWildcard<EVENT, NEW_STATE>(*this, state_left);
        observers_.template deliverTransitionHooksAfterWildcard<EVENT, NEW_STATE>(*this,
                                                                                  state_left);
        enterSubmachine<NEW_STATE>();
    }

    // --- the steps of a state change ----------------------------------------

    // A composite state's child machine is left before the state itself,
    // its active state for CHILD_LEFT_FOR. LEFT_FOR: what the exit hooks
    // see as the state left for
    template<concepts::state OLD_STATE, concepts::state LEFT_FOR,
             concepts::state CHILD_LEFT_FOR = mtl::nil_type>
    void leaveState([[maybe_unused]] alternative_t<OLD_STATE>& state)
    {
        if constexpr (internal::composite<OLD_STATE>) {
            state.template leaveChild<CHILD_LEFT_FOR>();
        }
        observers_.template deliverExitHooks<OLD_STATE, LEFT_FOR>(*this);
    }

    template<concepts::state NEW_STATE, typename... ARGs>
    void emplaceNewState(ARGs const&... args)
    {
        std::apply(
            [&](auto&... state_contexts) {
                current_.template emplace<alternative_t<NEW_STATE>>(args..., state_contexts...);
            },
            contexts_.template contextsOf<NEW_STATE>());
    }

    // inside: the index of the state that was active inside OLD_STATE,
    // where that is a composite
    template<concepts::state OLD_STATE, concepts::state NEW_STATE>
    void enterState([[maybe_unused]] std::size_t inside)
    {
        if constexpr (shown_inside<NEW_STATE, OLD_STATE>::value) {
            observers_.template deliverEnterHooksFromComposite<
                OLD_STATE, NEW_STATE,
                typename child_machine_of<OLD_STATE>::type::enabled_table::states>(*this, inside);
        } else {
            observers_.template deliverEnterHooks<OLD_STATE, NEW_STATE>(*this);
        }
    }

    template<concepts::state FROM_STATE, concepts::event EVENT, concepts::state TO_STATE>
    void notifyObservers()
    {
        observers_.template deliverTransitionHooks<FROM_STATE, EVENT, TO_STATE>(*this);
    }

    // A composite state's child machine is entered after the state
    // itself, from this machine's contexts and observers; its initial
    // state is entered from FROM
    template<concepts::state STATE, concepts::state FROM = mtl::nil_type>
    void enterSubmachine()
    {
        if constexpr (internal::composite<STATE>) {
            activeComposite<STATE>()->template enterChild<FROM>(contexts_, observers_);
        }
    }

    // The composite state's alternative while that state is active,
    // nullptr otherwise
    template<internal::composite COMPOSITE>
    [[nodiscard]] alternative_t<COMPOSITE>* activeComposite()
    {
        return std::get_if<alternative_t<COMPOSITE>>(&current_);
    }

    template<internal::composite COMPOSITE>
    [[nodiscard]] alternative_t<COMPOSITE> const* activeComposite() const
    {
        return std::get_if<alternative_t<COMPOSITE>>(&current_);
    }

    // --- the first state entered, the last one left -------------------------

    // FROM: mtl::nil_type for a root, the parent's state for a child
    template<concepts::state FIRST = initial_state, concepts::state FROM = mtl::nil_type>
    void enterInitialState()
    {
        beginProcessing();
        observers_.template deliverEnterHooks<FROM, FIRST>(*this);
        enterSubmachine<FIRST>();
        endProcessing();
    }

    // What a parent machine does to its child before destroying it, the
    // composite left for TO; a root's destructor runs no hooks
    template<concepts::state TO = mtl::nil_type>
    void leaveActiveState()
    {
        beginProcessing();
        leaveActiveStateFor<wildcard_exit_target_t<TO>>();
        endProcessing();
    }

    // For the composite state holding this machine, by index in the
    // states of this machine
    [[nodiscard]] std::size_t activeStateIndex() const
    {
        return current_.index();
    }

    // --- annotation query ---------------------------------------------------

    // Only the composite states with T somewhere below ask their child
    template<concepts::annotation T>
    void annotationOfActiveChild(std::optional<T>& annotation) const
    {
        using nesting_carriers =
            mtl::filter_t<composites, internal::nesting_carrier<T>::template pred>;
        [&]<internal::composite... NESTINGs>(mtl::typelist<NESTINGs...>) {
            static_cast<void>(
                ((activeComposite<NESTINGs>() != nullptr &&
                  (annotation = activeComposite<NESTINGs>()->child().template annotation<T>(),
                   true)) ||
                 ...));
        }(nesting_carriers{});
    }

    // A compare chain over the states carrying T, each yielding its constant
    template<concepts::annotation T>
    std::optional<T> annotationOfActiveState() const
    {
        using states   = typename TRANSITIONS::states;
        using carriers = mtl::filter_t<states, internal::carrying<T>::template pred>;
        return [this]<typename... CARRIERs>(mtl::typelist<CARRIERs...>) {
            std::optional<T> annotation;
            static_cast<void>(((current_.index() == mtl::index_of_v<CARRIERs, states> &&
                                (annotation = CARRIERs::annotations.template get<T>(), true)) ||
                               ...));
            return annotation;
        }(carriers{});
    }

    // --- the re-entrancy check ----------------------------------------------

    void beginProcessing()
    {
#if MTL_FSM_CHECKS
        MTL_FSM_ASSERT(!processing_, "fsm: process() re-entered from a hook");
        MTL_FSM_ASSERT(!current_.valueless_by_exception(),
                       "fsm: a state constructor threw, the machine has no state");
        processing_ = true;
#endif
    }

    void endProcessing()
    {
#if MTL_FSM_CHECKS
        processing_ = false;
#endif
    }

    // --- what the table must satisfy ----------------------------------------

    static_assert(!internal::is_unnamed_table_v<table>,
                  "StateMachine: the table needs a name of its own - struct my_table : "
                  "fsm::transition_table<...> {}; - unnamed, all of its transitions are "
                  "spelled out in every symbol of the machine, which is not good for compile "
                  "time and memory usage");

    // Once, at the root: an observer's proof walks the whole hierarchy
    // and would be wrong on a sub-table alone
    static constexpr bool observersValidated()
    {
        if constexpr (StateMachine::depth == 0) {
            return injected_observers::template all_observers_validate<table>;
        } else {
            return true;
        }
    }
    static_assert(StateMachine::observersValidated());

    // guards
    static_assert(guards::template no_guard_answered_by_two_observers<TRANSITIONS>,
                  "StateMachine: a guard is answered by more than one injected object");
    static_assert(guards::template every_guard_answered<TRANSITIONS>,
                  "StateMachine: a guard of the table has no static check and no injected "
                  "object answers it - inject one with bool check(GUARD, FROM const&[, EVENT "
                  "const&]) or bool check(GUARD)");

    // contexts
    static_assert(contexts::own_contexts_default_constructible,
                  "StateMachine: context types must be default constructible");
    static_assert(contexts::template every_state_constructible_from_its_contexts<TRANSITIONS>,
                  "StateMachine: a state must be constructible from its declared contexts "
                  "alone, in their order (default constructible without any)");
    static_assert(
        contexts::template parent_contexts_only_on_composites<TRANSITIONS>,
        "StateMachine: parent_contexts is declared by a state without a submachine");
    static_assert(
        contexts::template holds_parent_contexts_of_every_composite<TRANSITIONS>,
        "StateMachine: a submachine inherits a context its parent machine does not hold - a "
        "state of this table declares it, or this machine inherits it in turn");
    static_assert(contexts::template every_submachine_declares_its_parent_contexts<TRANSITIONS>,
                  "StateMachine: a submachine inherits a context no state of it (or of the "
                  "submachines inside it) declares");

    // submachines and the events they emit
    static_assert(submachines::template no_composite_nests_its_own_table<table>,
                  "StateMachine: a state's submachine is the table it belongs to");
    static_assert(submachines::annotations_exclusive_per_level,
                  "StateMachine: an annotation of a composite state may not recur in its "
                  "submachine - annotate at the level where the value changes");
    static_assert(submachines::template emitted_events_default_constructible<TRANSITIONS>,
                  "StateMachine: the event a state emits must be default constructible");
    static_assert(
        submachines::template every_composite_takes_emitted_events<TRANSITIONS, injected>,
        "StateMachine: a composite state has no transition for an event a state of its "
        "submachine emits");
    static_assert(
        submachines::template every_initial_in_its_submachine<injected>,
        "StateMachine: the initial state a composite state names is not a state of its "
        "submachine, or a final one");
    static_assert(
        submachines::template every_submachine_starts_silent<injected>,
        "StateMachine: the initial state of a submachine emits an event - nobody is there to "
        "take it yet");

    // --- data ---------------------------------------------------------------

    contexts contexts_;
    injected_observers observers_;
#if MTL_FSM_CHECKS
    bool processing_ = false;
#endif
    state_variant current_;
};

} // namespace fsm
