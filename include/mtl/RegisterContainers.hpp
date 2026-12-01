/*
 * Copyright (c) 2025 Alexander Wachter
 * Copyright (c) 2026 Leica Geosystems AG
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "Registers.hpp"
#include "RegisterAttributes.hpp"
#include "RegisterOperations.hpp"

#include <concepts>
#include <span>
#include <array>
namespace mtl{

template<concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT = internal::default_element_t<REGISTERS>>
class RegistersView {
public:
    using registers = get_register_list_t<REGISTERS>;
    static_assert(internal::all_datatypes_are_same_v<registers>, "registers must be of the same datatype");

    static constexpr std::size_t size = internal::element_count_v<registers, ELEMENT>;
    using value_type = ELEMENT;
    using view_type = std::span<const value_type, size>;

    constexpr RegistersView(view_type raw_data) noexcept : data(raw_data) {}

    template<concepts::any_content T>
    constexpr auto get() const noexcept
    {
        return getContent<T, registers>(data.data());
    }

private:
    view_type data;
};

template<concepts::any_content CONTENT>
class Value {
public:
    using content = CONTENT;
    using value_type = get_value_type_t<CONTENT>;
    constexpr Value(const value_type& v) noexcept : value(v) {}

    value_type value;
};

template<typename>
struct is_value : std::false_type {};

template<concepts::any_content CONTENT>
struct is_value<Value<CONTENT>> : std::true_type {};

template<typename T>
inline constexpr bool is_value_v = is_value<T>::value;

namespace concepts
{
template<typename T>
concept value = is_value_v<T>;
} // namespace concepts

template<concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT = internal::default_element_t<REGISTERS>>
class RegistersContainer {
public:
    using registers = get_register_list_t<REGISTERS>;
    static_assert(internal::all_datatypes_are_same_v<registers>, "registers must be of the same datatype");

    static constexpr std::size_t size = internal::element_count_v<registers, ELEMENT>;
    using value_type = ELEMENT;
    using span_type  = std::span<value_type, size>;
    using storage_type = std::array<value_type, size>;

    template<concepts::any_content T>
    auto get() const noexcept
    {
        return getContent<T, registers>(data.data());
    }

    template<concepts::any_content T>
    void set(const get_value_type_t<T>& value) noexcept
    {
        setContent<T, registers>(value, data.data());
    }

    void set(const concepts::value auto& value) noexcept
    {
        setContent<typename std::remove_reference_t<decltype(value)>::content, registers>(value.value, data.data());
    }

    // the registers of the other container, which this one has too
    template<concepts::reg... PARTs>
    void set(const RegistersContainer<typelist<PARTs...>, ELEMENT>& other) noexcept
    {
        static_assert((has_a_v<registers, PARTs> && ...), "the other container has registers this one has not");
        (set<content<PARTs>>(other.template get<content<PARTs>>()), ...);
    }

    void loadResetValues() noexcept
    {
        data = resetValues;
    }

    constexpr span_type getRaw() noexcept
    {
        return {data};
    }

private:
    static constexpr storage_type resetValues = reset_value_array_v<registers, ELEMENT>;
    storage_type data{};
};

// whether any of the contents is not zero, the contents may be in different registers of the container
template<concepts::content CONTENT, concepts::content... CONTENTs, concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
inline constexpr bool anyOf(const RegistersContainer<REGISTERS, ELEMENT>& registers) noexcept
{
    return ((registers.template get<CONTENT>() != get_value_type_t<CONTENT>{}) || ...
            || (registers.template get<CONTENTs>() != get_value_type_t<CONTENTs>{}));
}

template<concepts::reg_list REGISTERS>
struct address_groups
{
    using groups = group_contiguous_address_t<REGISTERS>;
    static constexpr std::size_t count = count_v<groups>;
    static constexpr std::array<std::size_t, count> sizes = mtl::group_size_array_v<groups>;
    static constexpr auto addresses = group_address_array_v<groups>;
};

template<concepts::reg_list REGISTERS>
struct each_address;

template<concepts::reg... REGs>
struct each_address<typelist<REGs...>>
{
    using groups = typelist<register_list<REGs>...>;
    static constexpr std::size_t count = count_v<groups>;
    static constexpr std::array<std::size_t, count> sizes = mtl::group_size_array_v<groups>;
    static constexpr auto addresses = group_address_array_v<groups>;
};

namespace internal
{
template<concepts::reg REG>
struct has_cached_bits : std::bool_constant<(get_mask_v<REG> & ~get_cache_exclude_mask_v<REG>) != 0U> {};

template<concepts::reg_list CACHED, concepts::reg_list PARTS>
struct registers_are_cached;

template<concepts::reg_list CACHED, concepts::reg... PARTs>
struct registers_are_cached<CACHED, typelist<PARTs...>>
    : std::bool_constant<((has_a_v<CACHED, PARTs> && ((get_mask_v<PARTs> & get_cache_exclude_mask_v<PARTs>) == 0U)) && ...)> {};

template<concepts::reg_list CACHED, concepts::reg_list PARTS>
struct any_register_is_cached;

template<concepts::reg_list CACHED, concepts::reg... PARTs>
struct any_register_is_cached<CACHED, typelist<PARTs...>> : std::bool_constant<(has_a_v<CACHED, PARTs> || ...)> {};

template<concepts::reg_list CACHED, concepts::content CONTENT, concepts::reg_list PARTS = touched_registers_t<CONTENT>>
struct content_is_cached;

template<concepts::reg_list CACHED, concepts::content CONTENT, concepts::reg... PARTs>
struct content_is_cached<CACHED, CONTENT, typelist<PARTs...>>
    : std::bool_constant<((has_a_v<CACHED, PARTs> && ((mask_in_register_v<CONTENT, PARTs> & get_cache_exclude_mask_v<PARTs>) == 0U)) && ...)> {};

template<concepts::reg_list CACHED, concepts::content_list CONTENTS>
struct contents_are_cached;

template<concepts::reg_list CACHED, concepts::content... CONTENTs>
struct contents_are_cached<CACHED, typelist<CONTENTs...>> : std::bool_constant<(content_is_cached<CACHED, CONTENTs>::value && ...)> {};

template<concepts::content_list CONTENTS, concepts::reg REG>
inline constexpr register_value_t<REG> uncovered_mask_v = static_cast<register_value_t<REG>>(get_mask_v<REG> & ~covered_mask_v<CONTENTS, REG>);

template<concepts::reg_list CACHED, concepts::content_list CONTENTS, concepts::reg REG>
struct others_are_cached
    : std::bool_constant<has_a_v<CACHED, REG> && ((uncovered_mask_v<CONTENTS, REG> & get_cache_exclude_mask_v<REG>) == 0U)> {};

template<concepts::any_content_list CONTENTS, concepts::reg_list REGISTERS = get_register_list_t<CONTENTS>>
struct covers_unknown_reset;

template<concepts::any_content_list CONTENTS, concepts::reg... REGs>
struct covers_unknown_reset<CONTENTS, typelist<REGs...>>
    : std::bool_constant<(((uncovered_mask_v<linearize_content_t<CONTENTS>, REGs> & get_unknown_reset_mask_v<REGs>) == 0U) && ...)> {};

template<concepts::any_content_list CONTENTS>
inline constexpr bool covers_unknown_reset_v = covers_unknown_reset<CONTENTS>::value;
} // namespace internal

template<concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT = internal::default_element_t<REGISTERS>>
class RegisterCache {
public:
    using registers = get_register_list_t<REGISTERS>;
    static_assert(internal::all_datatypes_are_same_v<registers>, "registers must be of the same datatype");
    static_assert(all_of_v<registers, internal::has_cached_bits>, "a register excluded from the cache in all its bits cannot be cached");

    static constexpr std::size_t size = internal::element_count_v<registers, ELEMENT>;
    using value_type = get_datatype_t<front_t<registers>>;
    using element_type = ELEMENT;
    using storage_type = std::array<element_type, size>;

    template<concepts::reg_list PARTS>
    static constexpr bool isCached() noexcept
    {
        return internal::registers_are_cached<registers, get_register_list_t<PARTS>>::value;
    }

    // whether the cache keeps the register, even with bits excluded from it
    template<concepts::reg PART>
    static constexpr bool isCached() noexcept
    {
        return has_a_v<registers, PART>;
    }

    // whether the cache keeps any of the registers, so an access to them has to update it
    template<concepts::reg_list PARTS>
    static constexpr bool isAnyCached() noexcept
    {
        return internal::any_register_is_cached<registers, get_register_list_t<PARTS>>::value;
    }

    template<concepts::any_content CONTENT>
    static constexpr bool isCached() noexcept
    {
        return internal::contents_are_cached<registers, internal::linearize_content_t<typelist<CONTENT>>>::value;
    }

    template<concepts::any_content_list CONTENTS, concepts::reg REG>
    static constexpr bool othersAreCached() noexcept
    {
        return internal::others_are_cached<registers, internal::linearize_content_t<CONTENTS>, REG>::value;
    }

    template<concepts::any_content CONTENT, concepts::reg REG>
    static constexpr bool othersAreCached() noexcept
    {
        return othersAreCached<typelist<CONTENT>, REG>();
    }

    template<concepts::any_content CONTENT>
    auto get() const noexcept
    {
        static_assert(isCached<CONTENT>(), "the content is not cached");
        return getContent<CONTENT, registers>(data.data());
    }

    template<concepts::reg PART>
    requires (get_register_count_v<PART> == 1U)
    void get(value_type& target) const noexcept
    {
        if constexpr (has_a_v<registers, PART>) {
            target = internal::loadPart<PART>(data.data() + internal::element_offset_v<PART, registers, element_type>);
        }
    }

    template<concepts::reg PART>
    requires (get_register_count_v<PART> == 1U)
    void set(const value_type& source) noexcept
    {
        if constexpr (has_a_v<registers, PART>) {
            internal::storePart<PART>(source, data.data() + internal::element_offset_v<PART, registers, element_type>);
        }
    }

    template<concepts::reg_list PARTS>
    void get(std::span<element_type, internal::element_count_v<PARTS, element_type>> target) const noexcept
    {
        [&]<concepts::reg... PARTs>(typelist<PARTs...>) {
            (getElements<PARTs>(target.data() + internal::element_offset_v<PARTs, PARTS, element_type>), ...);
        }(PARTS{});
    }

    template<concepts::reg_list PARTS>
    void set(std::span<const element_type, internal::element_count_v<PARTS, element_type>> source) noexcept
    {
        [&]<concepts::reg... PARTs>(typelist<PARTs...>) {
            (setElements<PARTs>(source.data() + internal::element_offset_v<PARTs, PARTS, element_type>), ...);
        }(PARTS{});
    }

    void loadResetValues() noexcept
    {
        data = resetValues;
    }

private:
    template<concepts::reg PART>
    void getElements(element_type* target) const noexcept
    {
        if constexpr (has_a_v<registers, PART>) {
            internal::storePart<PART>(internal::loadPart<PART>(data.data() + internal::element_offset_v<PART, registers, element_type>), target);
        }
    }

    template<concepts::reg PART>
    void setElements(const element_type* source) noexcept
    {
        if constexpr (has_a_v<registers, PART>) {
            internal::storePart<PART>(internal::loadPart<PART>(source), data.data() + internal::element_offset_v<PART, registers, element_type>);
        }
    }

    static constexpr storage_type resetValues = reset_value_array_v<registers, ELEMENT>;
    storage_type data = resetValues;
};

template<std::unsigned_integral ELEMENT>
class RegisterCache<typelist<>, ELEMENT> {
public:
    using registers = typelist<>;

    template<concepts::reg_list PARTS>
    static constexpr bool isCached() noexcept
    {
        return false;
    }

    template<concepts::reg PART>
    static constexpr bool isCached() noexcept
    {
        return false;
    }

    template<concepts::reg_list PARTS>
    static constexpr bool isAnyCached() noexcept
    {
        return false;
    }

    template<concepts::any_content CONTENT>
    static constexpr bool isCached() noexcept
    {
        return false;
    }

    template<concepts::any_content_list CONTENTS, concepts::reg REG>
    static constexpr bool othersAreCached() noexcept
    {
        return false;
    }

    template<concepts::any_content CONTENT, concepts::reg REG>
    static constexpr bool othersAreCached() noexcept
    {
        return false;
    }

    template<concepts::reg PART>
    constexpr void get(auto&) const noexcept {}

    template<concepts::reg PART>
    constexpr void set(const auto&) noexcept {}

    template<concepts::reg_list PARTS>
    constexpr void get(auto) const noexcept {}

    template<concepts::reg_list PARTS>
    constexpr void set(auto) noexcept {}

    constexpr void loadResetValues() noexcept {}
};

} // namespace mtl
