# McuTemplateLibrary (mtl)

Header-only C++20 for microcontrollers: typelists and compile-time
algorithms, and on top of them the registers of a device as types and
`fsm`, a template-based state machine whose tables are types. Also a Zephyr module, with a trace logger and
timer policies, and two host tools: a graph generator and a live viewer.

```
cmake -B build -G Ninja && cmake --build build && ./build/tests/TemplateMetaProgrammingTests
python3 -m unittest tools/fsmview/test_fsmview.py tools/dotgen/test_dotgen.py zephyr/scripts/test_fsm_dotgen.py
```

## Typelists and compile-time utilities

Everything is in namespace `mtl`; each `X` comes as a trait with `::type`
or `::value` and an `X_t`/`X_v` alias. Predicates and comparators are
template template parameters (`template<typename> typename PREDICATE`
yielding `::value`, `template<typename, typename> typename COMPARE`).

**`Typelist.hpp` - `mtl::typelist<Ts...>`**

| Name | Meaning |
|---|---|
| `typelist<Ts...>` | the list; `nil_type` is the "nothing" result of searches |
| `is_typelist_v<T>`, `concepts::typelist` | is T a typelist |
| `count_v<LIST>` | number of elements |
| `front_t<LIST>`, `back_t<LIST>` | first / last element |
| `at_t<INDEX, LIST>` | element by index (`__type_pack_element` when the compiler has it, otherwise an 8-at-a-time recursion) |
| `index_of_v<ELEMENT, LIST>` | index of the first occurrence |
| `append_t<T, LIST>`, `prepend_t<T, LIST>` | add at the back / front |
| `concat_t<LIST1, LIST2>` | concatenation |
| `reverse_t<LIST>` | reversed order |
| `remove_front_t<LIST>`, `remove_back_t<LIST>`, `remove_at_t<INDEX, LIST>` | drop one element |
| `linearize_t<LIST>` | flatten nested typelists into one |
| `rebind_t<LIST, TARGET>` | `TARGET<Ts...>` for any variadic template (`std::variant`, `std::tuple`) |
| `common_type_t<LIST>`, `common_value_type_t<LIST>` | `std::common_type` of the elements / of their `value_type`s |

**`TypelistAlgorithms.hpp`**

| Name | Meaning |
|---|---|
| `all_of_v`, `any_of_v`, `none_of_v<LIST, PREDICATE>` | quantifiers |
| `has_a_v<LIST, T>` | membership |
| `count_if_v<LIST, PREDICATE>` | how many elements satisfy the predicate |
| `find_if_t<LIST, PREDICATE>` | first element satisfying it, `nil_type` if none |
| `filter_t<LIST, PREDICATE>`, `remove_if_t<LIST, PREDICATE>` | keep / drop the elements satisfying it |
| `transform_t<LIST, OPERATION>` | apply `OPERATION<T>::type` to each element |
| `unique_t<LIST>` | deduplicate, keeping the first occurrence (`unique_keep_last_t` keeps the last) |
| `sort_t<LIST, COMPARE>` | insertion sort by a comparator |
| `min_t`, `max_t<LIST, COMPARE>` | the extreme element; the default comparators order by `::value` |
| `sum_v<LIST>` | sum of the elements' `::value` |
| `gt_size`, `lt_size`, `gt_size_v`, `lt_size_v<T1, T2>` | comparators by `sizeof`, for `sort_t`/`min_t`/`max_t` |

**`TypeName.hpp`** - `type_name<T>()` (the compiler's spelling),
`short_name<T>()` (namespaces and template arguments stripped), both
`constexpr std::string_view`; `short_name_of<T>` the short name as a
null-terminated `char const*` in static storage, for C APIs and
deferred loggers. `value_name<V>()` / `short_value_name<V>()` spell a
constant of structural type (`ns::color::red` / `color::red`,
`ns::lamp{true}` / `lamp{true}`), for diagrams of constexpr annotations;
nested members inside the braces are the compiler's spelling (GCC
`pair{ns::lamp{false}, ns::color::green}`, Clang `pair{{false}, 1}`).

**`Utils.hpp`** - `width_to_uint_t<WIDTH>` / `width_to_int_t<WIDTH>`:
the smallest fixed-width integer holding WIDTH bits (`bool` for 1);
the `_exact` forms accept 1, 8, 16, 32, 64 only.

## Registers

`Registers.hpp`, `RegisterAttributes.hpp`, `RegisterOperations.hpp`,
`RegisterContainers.hpp`: the registers of a device and their contents
as types. The types say where every bit is; reading and writing a
content is code the compiler builds from them, so a driver names
contents and never handles masks or shifts.

- **A register** is `reg<address<T, A>, datatype<D>, ATTRIBUTEs...>`. The
  address has a value type and a byte order of its own
  (`address<std::uint16_t, 0x1000, little_endian>`). Attributes:
  `reset_value<V>`; `register_count<N>` with `big_endian` or
  `little_endian` for a value over N consecutive addresses; `readonly`,
  `writeonly`; and bit ranges `reserved<offset<O>, width<W>>`,
  `unknown_reset<...>` (bits without a known reset value) and
  `cache_exclude<...>` (bits never taken from a cache, a self-clearing
  bit for example).
- **A content** is `content<REG, offset<O>, width<W>, ...>`, a bit field
  of one register, the whole register by default; `sign` makes it
  signed, `enum_type<E>` an enum. `multireg_content<content_list<A, B>>`
  joins contents of several registers into one value.
- **Containers.** `RegistersContainer<REGISTERS>` holds the raw elements
  of registers: `get<CONTENT>()`, `set<CONTENT>(value)`,
  `set(Value<CONTENT>)`, `loadResetValues()`, `getRaw()`.
  `RegistersView` reads contents from a span, `RegisterCache` keeps the
  registers whose value is known without a read. `Value<CONTENT>` is a
  value together with the content it belongs to, and
  `get_register_list_t<CONTENTS>` the sorted registers some contents
  need.
- **Grouping.** `address_groups<REGISTERS>` splits registers into runs
  of consecutive addresses, one transfer each on a device with auto
  increment; `each_address<REGISTERS>` gives every register a transfer
  of its own.
- **Checked at compile time**: a container's registers share one
  datatype, the addresses of one access one data type, and a register
  over several addresses has a byte order.

## fsm - the state machine

`include/mtl/StateMachine.hpp` (the parts live in
`include/mtl/statemachine/`). A machine is `fsm::StateMachine<TABLE,
OBSERVERs...>`; events go in through `process(event)`, which returns
whether a transition fired.

### Features

- **Tables are types.** A table is a list of `fsm::transition<fsm::from<A>,
  fsm::on<E>, fsm::to<B>>` (roles in any order, an optional
  `fsm::guard<G, ...>`), plus an optional `fsm::initial<S>`. The state set is
  derived from the table. The table a machine runs is a struct of its
  own - `struct my_table : fsm::transition_table<...> {}` - and the
  machine refuses an unnamed one: the short name stands for the table in
  every symbol, which keeps compile time and memory down. An unnamed
  `fsm::transition_table<...>` among the entries contributes its
  entries in place, so tables compose from the transitions they share:
  `using shared = fsm::transition_table<...>;` then `struct my_table :
  fsm::transition_table<shared, ...> {}`.
- **States are plain classes**, constructed on entry and destroyed on
  exit: the constructor and the destructor are the entry and exit hooks.
  Optional members are detected: `static constexpr timeout`, and any
  `static constexpr` annotation an observer watches. The initial state
  is the first state of the first transition unless `fsm::initial<S>`
  says otherwise.
- **Events carry payload.** A target state constructible from the event
  is constructed from it; otherwise it is default-constructed.
- **Guards** gate a transition with `check(state, event)`, `check(state)`
  or `check()`, the most specific form provided. A guard in the table is
  a question, a tag type; either it answers itself with a static `check`,
  or an object injected into the machine like an observer answers it
  with the same forms and the tag in front, `bool check(above_limit,
  reading const&, reading_done const& event)`. The table names the
  question, not the answerer, so it stays free of the answerer's type,
  a host test injects a mock, and a runtime limit changes the machine's
  behavior from outside. An injected answer wins over a static one; a
  question nobody answers, or two objects answer, is a `static_assert`.
  An object may answer guards and observe at once. `fsm::guard<A, B>`
  asks every part in order (short-circuit) and `fsm::not_<G>` inverts
  one, so guards stay primitive and reusable; a disjunction is the next
  alternative of the same pair.
- **Alternatives.** One `(state, event)` pair may have several entries:
  the first whose guard passes fires; an unguarded entry is the
  catch-all.
- **Wildcard.** `fsm::from<fsm::any_state>` matches every state; a state's
  own entry for the event overrides it.
- **Internal transitions.** `fsm::internal_transition<from<S>, on<E>>`
  handles E inside S via `S::handle(E const&)`: no exit, no entry, no
  timer restart.
- **Context.** A state declaring `using contexts = fsm::contexts<A, B>;`
  is constructed with machine-owned instances of those types, in that
  order, shared by every state naming them and surviving transitions: a
  retry budget, a running count. Data of different lifetimes goes into
  different types, so a state resets one by assignment and declares
  only what it touches.
- **Features as tags.** A state declares `using feature = tag;`, an
  observer `using enables = tag;` (or a typelist of tags) - or the tag
  declares `using enabled_by = guard;` and whoever answers that guard
  question enables it. The machine
  runs its table minus every feature no injected observer enables -
  the tagged states and every entry touching them, `initial<>`
  included - at every level of a hierarchy, so the table shrinks with
  the observers and keeps its name (`fsm::enabled_table_t` shows the
  result; `remove_disabled_features_t` / `remove_features_t` filter a
  timer-range map or an entry list by hand).
- **Observers** are the only extension point. Injected by reference,
  they get `onExit<STATE>`, `onEnter<STATE>` and `onTransition<EVENT,
  TO>` hooks - or the edge forms `onExitFrom<FROM, TO>`,
  `onEnterFrom<FROM, TO>`, `onTransitionFrom<FROM, EVENT, TO>` when a
  hook needs both states - each optional, and a compile-time
  `validate<TABLE>()`. Built on them: `fsm::timed<TIMER>`
  (state timeouts through an injected timer policy), `fsm::observing`
  (value observers on state annotations, with compile-time change
  suppression: one named member via `observe_static`, or a state's
  `static constexpr auto annotations = fsm::annotate(a, b, c)` whose
  elements reach the observer's `notifyEntry`/`notifyExit` overloads by
  type, each suppressed on its own; an instance's values - an event
  payload, a computed report - the same way from `auto values() const {
  return fsm::annotate_ref(message, report()); }`, delivered on every
  edge), `fsm::tracing` (transition trace lines),
  `fsm::ObserverGroup` (several observers as one). A state feature no
  observer consumes is silently unobserved. Observers should watch
  annotations, not states: an observer naming a state (`if constexpr
  (std::is_same_v<STATE, reading>)`) is coupled to that table, while
  one consuming `led_pattern` works with any table whose states carry
  it - the table author decides what each state means, the observer
  only what to do with it.
- **Checked at compile time.** Malformed transitions, dead alternatives,
  an `initial<>` that is no state, timed states without a timeout
  transition (with `fsm::timed`), guards nobody answers or two objects
  answer,
  reachability and timeout bounds (`fsm::all_states_reachable_v`,
  `fsm::timeouts_within_bounds_v`), observer coverage
  (`fsm::all_states_notified_v`), and an observer's declared
  annotations (`using observes = fsm::annotations<a, b>;`) being carried
  by some state of every table it is injected into.
- **Concepts are the types.** A template parameter says what it is:
  `fsm::concepts::state`, `event`, `guard`, `transition`,
  `transition_table`, `observer`, `context`, `annotation`. The lists a
  state machine is declared with carry them: `fsm::contexts<...>`,
  `fsm::annotations<...>`, `fsm::events<...>`, `fsm::observers<...>`,
  and `fsm::timer_ranges<...>` for a timer-range map, which like a
  table takes other maps in place of their entries.
- **Small.** Transition bodies are instantiated per edge, not per event;
  wildcard transitions fire through one shared body per target when no
  observer could tell the source apart; dispatch is a fold, no tables.
- **Queued when events come from everywhere.** `process()` is not
  re-entrant and not thread-safe; `fsm::QueuedMachine<TABLE, CAPACITY,
  WORK, LOCK, OBSERVERs...>` owns the machine and makes `process()` an
  enqueue into a bounded FIFO, drained one completed transition at a
  time by a WORK policy (inline by default, a real work queue with a
  LOCK policy to be callable from ISRs). A hook that reports an event
  gets ordered delivery instead of re-entrancy, and timers latch their
  expiry (`fsm::timed<fsm::OwningQueuedTimer<TIMER>>`, one line), so a
  stale timeout cannot reach the wrong state. On Zephyr
  `mtl::zephyr::StateMachine machine{mtl::zephyr::table<my_table>,
  observers...};` is all of it in one declaration: the timers the table
  needs, a workqueue of its own, the event buffer under a spinlock,
  observer types deduced, sizes from Kconfig.
  `StateMachineOnSharedWorkqueue` drains on a `mtl::zephyr::WorkQueue`
  several machines share; `ConfiguredStateMachine` takes
  `mtl::zephyr::config<machine_config{...}>` to override the sizes.
  Both samples run this way.

### Rules and edge cases

- `process()` returns false when the state has no entry for the event or
  every alternative's guard refuses. Nothing runs then: no exit, no
  entry, no hook, and a running timeout keeps running. A refused
  `fsm::timeout` would leave a timed state without its one-shot timer,
  so `fsm::timed` requires an unguarded `fsm::timeout` alternative for
  every timed state (`fsm::deadlined` likewise for `fsm::deadline`).
- Alternatives are tried in table order. An unguarded entry must be the
  last of its `(state, event)` group; anything after it could never
  fire, so a second unguarded entry - a plain duplicate included - is a
  `static_assert`.
- The wildcard is the last alternative: a state's own `(state, event)`
  group is tried first, then the wildcard group. An unguarded own entry
  therefore overrides the wildcard - that is how a state is exempted
  from one - while a guarded own entry that refuses falls through to
  it. The wildcard matches its own target too (a full self-transition).
- A table entry `fsm::final<STATE>` marks a state the machine ends in.
  Nothing leaves it: no transition may name it as its source and the
  wildcard does not apply to it. `isFinished()` tells whether the
  machine rests in one.
- A state of a submachine may declare `using emits = EVENT;`. Entering
  it hands that event to the machine above, where the composite
  state's transitions - guards included - decide whether the composite
  state is left or the submachine carries on. The event is taken once,
  in the run that entered the state, whether an outside event or the
  sub-state's own timer brought the submachine there. A composite state
  must have a transition for every event its submachine emits.
- Internal transitions group with regular ones as alternatives, take a
  guard like any other, and do not support `from<any_state>`.
- Order on a transition: observers' exit hooks (old state alive), the
  old state is destroyed and the new one constructed, observers' entry
  hooks, observers' transition hooks. Observers run in injection order:
  put `fsm::timed` first so timers are armed before anything is
  notified, a tracer last so its line follows the effects.
- On construction the initial state is entered with
  `FROM = mtl::nil_type`; no transition hook fires. A wildcard changes
  the state through one shared body for every source; a hook of one
  state costs one body per state, a hook of the edge one per edge and,
  on a wildcard, one per possible source - the author of an observer
  decides between flash and exactness by the form of the hook.
- `fsm::observing` notifies a value only when it changes between the two
  states, decided at compile time, wherever the edge is known: every
  exact edge, and the exit side of a wildcard. A wildcard's entry has no
  edge to compare against, so there every value of the state entered is
  notified - the one place a driver may see the value it already holds.
- Context types are default-constructible; context states need a
  constructor from their declared contexts `(A&, B&)` and may add
  `(event const&, A&, B&)`. Context is never reset by the machine - a
  state's constructor does it.
- Guards run before any exit action, on the still-current state; the
  event form sees the payload before it is delivered.
- `process()` is not re-entrant and not thread-safe: the timer policy's
  callback and every other event source must run in one context
  (Zephyr: one workqueue). Observers hand out the machine's address and
  may keep it, so the machine is neither copyable nor movable.
- Machine ids: trace lines and graphs name a machine by its table's
  short type name, so every instantiation of a templated table reads
  alike.

## Zephyr

The repository is a Zephyr module (`zephyr/module.yml`, name `mtl`).
`CONFIG_MTL` adds the headers, `CONFIG_MTL_FSM_TRACE` the `mtl_fsm` log
module with `mtl::zephyr::TraceLogger`; `mtl::zephyr::IsrTimer` and
`WorkqueueTimer` are timer policies for `fsm::timed`. Samples:
`zephyr/samples/traffic_light` (minimal) and `zephyr/samples/sensor`
(a tour of the features above). Listing the repository in a west
manifest with `west-commands: zephyr/scripts/west-commands.yml` adds
`west fsm_dotgen` and `west fsm_liveview`.

## Tools

- `tools/dotgen`: finds the tables in a source tree and writes one
  Graphviz `.dot` per table, built with the host compiler. The graph is
  titled with its name, and a node lists the state's timeout and its
  annotation set as values (`color::red`, `lamp{true}`), so the graph
  shows what each state switches.
- `tools/fsmview`: live and replay viewer in the browser, fed by trace
  lines from a serial port, TCP, a pipe or a saved log.
