/*
 * Copyright (c) 2025 Alexander Wachter
 * Copyright (c) 2026 Leica Geosystems AG
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "Typelist.hpp"
#include "Registers.hpp"
#include "RegisterAttributes.hpp"

#include <array>
#include <cstdint>
#include <type_traits>
#include <concepts>
#include <utility>

namespace mtl
{

template<std::unsigned_integral T>
constexpr T genMask(std::unsigned_integral auto width, std::unsigned_integral auto offset) noexcept
{
    return (width >= sizeof(T) * 8U) ? std::numeric_limits<T>::max() << offset : ((static_cast<T>(1U) << width) - static_cast<T>(1U)) << offset;
}

template<typename>
struct get_mask;

template<typename T>
inline constexpr auto get_mask_v = get_mask<T>::value;

namespace internal
{
template<concepts::reg REG>
using register_value_t = width_to_uint_t<get_width_v<REG>>;
} // namespace internal

template<concepts::content T>
struct get_mask<T>
{
    using value_type = internal::register_value_t<get_register_t<T>>;
    static constexpr value_type value = genMask<value_type>(get_width_v<T>, get_offset_v<T>);
};

namespace internal
{
template<std::unsigned_integral, concepts::typelist>
struct unfold_mask;

template<std::unsigned_integral T>
struct unfold_mask<T, typelist<>> : std::integral_constant<T, 0U> {};

template<std::unsigned_integral T, typename... RANGEs>
struct unfold_mask<T, typelist<RANGEs...>> : std::integral_constant<T, (genMask<T>(get_width_v<RANGEs>, get_offset_v<RANGEs>) | ...)> {};
} // namespace internal

template<concepts::reg REG>
struct get_reserved_mask : internal::unfold_mask<internal::register_value_t<REG>, get_reserved_t<REG>> {};

template<concepts::reg REG>
inline constexpr auto get_reserved_mask_v = get_reserved_mask<REG>::value;

template<concepts::reg REG>
struct get_cache_exclude_mask : internal::unfold_mask<internal::register_value_t<REG>, get_cache_exclude_t<REG>> {};

template<concepts::reg REG>
inline constexpr auto get_cache_exclude_mask_v = get_cache_exclude_mask<REG>::value;

template<concepts::reg REG>
struct get_unknown_reset_mask : internal::unfold_mask<internal::register_value_t<REG>, get_unknown_reset_t<REG>> {};

template<concepts::reg REG>
inline constexpr auto get_unknown_reset_mask_v = get_unknown_reset_mask<REG>::value;

template<concepts::reg REG>
struct get_mask<REG>
    : std::integral_constant<internal::register_value_t<REG>,
                             static_cast<internal::register_value_t<REG>>(genMask<internal::register_value_t<REG>>(get_width_v<REG>, 0U) & ~get_reserved_mask_v<REG>)> {};

namespace internal
{
template<concepts::reg PART, concepts::reg REG>
struct position_in_register
    : std::integral_constant<std::size_t, is_big_endian_v<REG> ? (get_address_v<REG> + get_register_count_v<REG> - 1U - get_address_v<PART>)
                                                               : (get_address_v<PART> - get_address_v<REG>)> {};

template<concepts::reg PART, concepts::reg REG>
inline constexpr std::size_t position_in_register_v = position_in_register<PART, REG>::value;

template<concepts::content CONTENT, concepts::reg REG>
struct mask_in_register : std::integral_constant<register_value_t<REG>, 0U> {};

template<concepts::content CONTENT, concepts::reg REG>
requires (has_a_v<expand_register_t<get_register_t<CONTENT>>, REG>)
struct mask_in_register<CONTENT, REG>
    : std::integral_constant<register_value_t<REG>,
                             static_cast<register_value_t<REG>>(get_mask_v<CONTENT> >> (position_in_register_v<REG, get_register_t<CONTENT>> * sizeof(get_datatype_t<REG>) * 8U))> {};

template<concepts::content CONTENT, concepts::reg REG>
inline constexpr register_value_t<REG> mask_in_register_v = mask_in_register<CONTENT, REG>::value;

template<concepts::content_list CONTENTS, concepts::reg REG>
struct covered_mask;

template<concepts::content... CONTENTs, concepts::reg REG>
struct covered_mask<typelist<CONTENTs...>, REG>
    : std::integral_constant<register_value_t<REG>, static_cast<register_value_t<REG>>((register_value_t<REG>{0U} | ... | mask_in_register_v<CONTENTs, REG>))> {};

template<concepts::content_list CONTENTS, concepts::reg REG>
inline constexpr register_value_t<REG> covered_mask_v = covered_mask<CONTENTS, REG>::value;
} // namespace internal

template<typename, typename>
struct reg_is_fully_defined;

template<typename C, typename R>
inline constexpr bool reg_is_fully_defined_v = reg_is_fully_defined<C, R>::value;

template<concepts::any_content_list CONTENTS, concepts::reg... REGs>
struct reg_is_fully_defined<CONTENTS, typelist<REGs...>>
    : std::bool_constant<(((internal::covered_mask_v<internal::linearize_content_t<CONTENTS>, REGs> & get_mask_v<REGs>) == get_mask_v<REGs>) && ...)> {};

template<concepts::content CONTENT, concepts::reg REG>
struct reg_is_fully_defined<CONTENT, REG> : reg_is_fully_defined<typelist<CONTENT>, typelist<REG>> {};

template<concepts::reg_list REGISTERS>
struct has_reserved_reset_bits;

template<concepts::reg... REGs>
struct has_reserved_reset_bits<typelist<REGs...>>
    : std::bool_constant<(((get_reset_value_v<REGs> & get_reserved_mask_v<REGs>) != 0U) || ...)> {};

template<typename REGISTERS>
inline constexpr bool has_reserved_reset_bits_v = has_reserved_reset_bits<REGISTERS>::value;

namespace internal
{

template<concepts::typelist LIST>
struct all_datatypes_are_same
{
    using data_type = get_datatype_t<front_t<LIST>>;

    template<typename T> struct same_type : std::is_same<T, data_type> {};
    static constexpr bool value = all_of_v<transform_t<LIST, get_datatype>, same_type>;
};

template<typename T>
inline constexpr bool all_datatypes_are_same_v = all_datatypes_are_same<T>::value;

template<concepts::reg_list REGISTERS>
struct default_element : std::type_identity<get_datatype_t<front_t<REGISTERS>>> {};

template<>
struct default_element<typelist<>> : std::type_identity<std::uint8_t> {};

template<concepts::reg_list REGISTERS>
using default_element_t = typename default_element<REGISTERS>::type;

template<concepts::reg REG, std::unsigned_integral ELEMENT>
inline constexpr std::size_t elements_per_register_v
    = (sizeof(get_datatype_t<REG>) > sizeof(ELEMENT)) ? (sizeof(get_datatype_t<REG>) / sizeof(ELEMENT)) : 1U;

template<concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
inline constexpr std::size_t element_count_v = count_v<REGISTERS> * elements_per_register_v<front_t<REGISTERS>, ELEMENT>;

template<concepts::reg PART, concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
inline constexpr std::size_t element_offset_v = index_of_v<PART, REGISTERS> * elements_per_register_v<PART, ELEMENT>;

template<concepts::reg PART, std::unsigned_integral ELEMENT, std::size_t INDEX>
inline constexpr std::size_t element_shift_v
    = (is_big_endian_v<PART> ? (elements_per_register_v<PART, ELEMENT> - 1U - INDEX) : INDEX) * sizeof(ELEMENT) * 8U;

template<concepts::reg PART, std::unsigned_integral ELEMENT>
inline constexpr bool element_order_is_defined_v
    = (elements_per_register_v<PART, ELEMENT> == 1U) || has_a_v<get_attributes_t<PART>, big_endian> || has_a_v<get_attributes_t<PART>, little_endian>;

template<concepts::reg PART, std::unsigned_integral ELEMENT>
[[gnu::always_inline]] inline constexpr get_datatype_t<PART> loadPart(const ELEMENT* elements) noexcept
{
    static_assert(element_order_is_defined_v<PART, ELEMENT>, "a register stored in more than one element needs big_endian or little_endian");
    using datatype = get_datatype_t<PART>;
    if constexpr (elements_per_register_v<PART, ELEMENT> == 1U) {
        return static_cast<datatype>(elements[0]);
    } else {
        return [&]<std::size_t... INDICEs>(std::index_sequence<INDICEs...>) {
            return static_cast<datatype>((datatype{0U} | ... | static_cast<datatype>(static_cast<datatype>(elements[INDICEs]) << element_shift_v<PART, ELEMENT, INDICEs>)));
        }(std::make_index_sequence<elements_per_register_v<PART, ELEMENT>>{});
    }
}

template<concepts::reg PART, std::unsigned_integral ELEMENT>
[[gnu::always_inline]] inline constexpr void storePart(get_datatype_t<PART> value, ELEMENT* elements) noexcept
{
    static_assert(element_order_is_defined_v<PART, ELEMENT>, "a register stored in more than one element needs big_endian or little_endian");
    if constexpr (elements_per_register_v<PART, ELEMENT> == 1U) {
        elements[0] = static_cast<ELEMENT>(value);
    } else {
        [&]<std::size_t... INDICEs>(std::index_sequence<INDICEs...>) {
            ((elements[INDICEs] = static_cast<ELEMENT>(value >> element_shift_v<PART, ELEMENT, INDICEs>)), ...);
        }(std::make_index_sequence<elements_per_register_v<PART, ELEMENT>>{});
    }
}

template<concepts::reg_list REGISTERS, concepts::reg_list PARTS, std::unsigned_integral ELEMENT>
struct register_access;

template<concepts::reg_list REGISTERS, concepts::reg... PARTs, std::unsigned_integral ELEMENT>
struct register_access<REGISTERS, typelist<PARTs...>, ELEMENT>
{
    using stored_type = std::remove_const_t<get_datatype_t<front_t<REGISTERS>>>;
    using element_type = ELEMENT;

    template<concepts::reg PART>
    static constexpr std::size_t shift = index_of_v<PART, typelist<PARTs...>> * sizeof(stored_type) * 8U;

    template<concepts::reg PART, std::unsigned_integral VALUE, VALUE MASK>
    static constexpr bool touches = (static_cast<stored_type>(MASK >> shift<PART>) != 0U);

    template<concepts::reg PART, std::size_t OFFSET, std::unsigned_integral VALUE>
    static constexpr VALUE fromPart(stored_type part) noexcept
    {
        if constexpr (OFFSET >= shift<PART>) {
            return static_cast<VALUE>(part >> (OFFSET - shift<PART>));
        } else {
            return static_cast<VALUE>(static_cast<VALUE>(part) << (shift<PART> - OFFSET));
        }
    }

    template<concepts::reg PART, std::size_t OFFSET, std::unsigned_integral VALUE>
    static constexpr stored_type toPart(VALUE raw) noexcept
    {
        if constexpr (OFFSET >= shift<PART>) {
            return static_cast<stored_type>(raw << (OFFSET - shift<PART>));
        } else {
            return static_cast<stored_type>(raw >> (shift<PART> - OFFSET));
        }
    }

    template<concepts::reg PART, std::unsigned_integral VALUE, VALUE MASK, std::size_t OFFSET>
    static constexpr VALUE extractPart(const element_type* data) noexcept
    {
        if constexpr (touches<PART, VALUE, MASK>) {
            constexpr auto part_mask = static_cast<stored_type>(MASK >> shift<PART>);
            const auto masked = static_cast<stored_type>(loadPart<PART>(data + element_offset_v<PART, REGISTERS, element_type>) & part_mask);
            return fromPart<PART, OFFSET, VALUE>(masked);
        } else {
            return VALUE{0U};
        }
    }

    template<concepts::reg PART, std::unsigned_integral VALUE, VALUE MASK, std::size_t OFFSET>
    static constexpr void insertPart(VALUE raw, element_type* data) noexcept
    {
        if constexpr (touches<PART, VALUE, MASK>) {
            element_type* const elements = data + element_offset_v<PART, REGISTERS, element_type>;
            constexpr auto part_mask = static_cast<stored_type>(MASK >> shift<PART>);
            const auto part = toPart<PART, OFFSET>(raw);
            if constexpr (part_mask == static_cast<stored_type>(~stored_type{0U})) {
                storePart<PART>(part, elements);
            } else {
                storePart<PART>(static_cast<stored_type>((loadPart<PART>(elements) & static_cast<stored_type>(~part_mask)) | (part & part_mask)), elements);
            }
        }
    }

    template<concepts::content CONTENT>
    static constexpr auto extract(const element_type* data) noexcept
    {
        using value_type = register_value_t<get_register_t<CONTENT>>;
        return static_cast<value_type>((extractPart<PARTs, value_type, get_mask_v<CONTENT>, get_offset_v<CONTENT>>(data) | ...));
    }

    template<concepts::content CONTENT>
    static constexpr void insert(register_value_t<get_register_t<CONTENT>> raw, element_type* data) noexcept
    {
        using value_type = register_value_t<get_register_t<CONTENT>>;
        (insertPart<PARTs, value_type, get_mask_v<CONTENT>, get_offset_v<CONTENT>>(raw, data), ...);
    }
};

template<concepts::content T, concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
inline constexpr auto readContent(const ELEMENT* data) noexcept
{
    return register_access<REGISTERS, expand_register_t<get_register_t<T>>, ELEMENT>::template extract<T>(data);
}

template<concepts::content T, concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
inline constexpr void writeContent(register_value_t<get_register_t<T>> raw, ELEMENT* data) noexcept
{
    register_access<REGISTERS, expand_register_t<get_register_t<T>>, ELEMENT>::template insert<T>(raw, data);
}

template<concepts::content T, concepts::content_list LIST>
struct value_shift;

template<concepts::content T, concepts::content... CONTENTs>
struct value_shift<T, typelist<T, CONTENTs...>> : std::integral_constant<unsigned int, 0> {};

template<concepts::content T, concepts::content FIRST, concepts::content... RESTs>
struct value_shift<T, typelist<FIRST, RESTs...>> : std::integral_constant<unsigned int, value_shift<T, typelist<RESTs...>>::value + get_width_v<FIRST>> {};

template<concepts::reg_list REGISTERS, concepts::content_list CONTENTS, std::unsigned_integral ELEMENT>
struct multireg_access;

template<concepts::reg_list REGISTERS, concepts::content... CONTENTs, std::unsigned_integral ELEMENT>
struct multireg_access<REGISTERS, typelist<CONTENTs...>, ELEMENT>
{
    using contents = typelist<CONTENTs...>;
    using element_type = ELEMENT;
    using value_type = get_datatype_t<contents>;

    template<concepts::content T>
    static constexpr value_type getPart(const element_type* data) noexcept
    {
        constexpr auto shift = value_shift<T, contents>::value;
        return static_cast<value_type>(static_cast<value_type>(readContent<T, REGISTERS>(data)) << shift);
    }

    static constexpr value_type getContent(const element_type* data) noexcept
    {
        return (getPart<CONTENTs>(data) | ...);
    }

    template<concepts::content T>
    static constexpr void setPart(std::integral auto value, element_type* data) noexcept
    {
        constexpr auto shift = value_shift<T, contents>::value;
        writeContent<T, REGISTERS>(static_cast<register_value_t<get_register_t<T>>>(value >> shift), data);
    }

    static constexpr void setContent(std::integral auto value, element_type* data) noexcept
    {
        (setPart<CONTENTs>(value, data), ...);
    }

};

template<concepts::any_content T>
inline constexpr get_value_type_t<T> toContentValue(std::unsigned_integral auto raw) noexcept
{
    using datatype = get_datatype_t<T>;
    if constexpr (has_enum_type_v<T>) {
        return static_cast<get_enum_type_t<T>>(raw);
    } else if constexpr (is_signed_v<T>) {
        constexpr auto unused = sizeof(datatype) * 8U - get_width_v<T>;
        const auto shifted_up = static_cast<datatype>(static_cast<std::make_unsigned_t<datatype>>(raw) << unused);
        return static_cast<datatype>(shifted_up >> unused);
    } else {
        return static_cast<datatype>(raw);
    }
}

template<concepts::typelist LIST, std::integral T = common_value_type_t<LIST>>
struct list_values_to_array;

template<std::integral T, typename... ELEMENTs>
struct list_values_to_array<typelist<ELEMENTs...>, T>
{
    static constexpr std::size_t size = sizeof...(ELEMENTs);
    using value_type = std::array<T, size>;
    static constexpr value_type value = {{ELEMENTs::value...}};
};

} // namespace internal

template<typename>
struct address_array;

template<concepts::reg_list REGISTERS>
struct address_array<REGISTERS> {
    using addresses = address_list_t<REGISTERS>;

    static constexpr std::size_t size = count_v<addresses>;
    using value_type = std::array<address_datatype_t<addresses>, size>;

    static constexpr value_type value = internal::list_values_to_array<addresses>::value;
};

template<concepts::any_content_list CONTENTS>
struct address_array<CONTENTS>
    : address_array<get_register_list_t<CONTENTS>> {};


namespace internal {

template<concepts::reg_list>
struct group_contiguous_helper;

template<concepts::reg FIRST>
struct group_contiguous_helper<register_list<FIRST>>
{
    using groups = typelist<>;
    using current_group = register_list<FIRST>;
};

template<concepts::reg FIRST, concepts::reg... RESTs>
struct group_contiguous_helper<register_list<FIRST, RESTs...>>
{
    using recursive = group_contiguous_helper<register_list<RESTs...>>;
    static constexpr bool is_previous_address = get_address_v<FIRST> + 1 == get_address_v<front_t<typename recursive::current_group>>;

    using groups = std::conditional_t<is_previous_address, typename recursive::groups, prepend_t<typename recursive::current_group, typename recursive::groups>>;
    using current_group = std::conditional_t<is_previous_address, prepend_t<FIRST, typename recursive::current_group>, typelist<FIRST>>;
};

template<concepts::reg_list LIST>
struct group_contiguous_helper_final
{
    using groups = group_contiguous_helper<LIST>;
    using type = prepend_t<typename groups::current_group, typename groups::groups>;
};

} // namespace internal

template<concepts::reg_list LIST>
struct group_contiguous_address
{
    using type = typename internal::group_contiguous_helper_final<LIST>::type;
};

template<concepts::reg_list LIST>
using group_contiguous_address_t = typename group_contiguous_address<LIST>::type;

template<concepts::typelist REG_GROUPS>
struct group_address_array;

template<concepts::typelist... REG_GROUPs>
struct group_address_array<typelist<REG_GROUPs...>>
    : address_array<register_list<front_t<REG_GROUPs>...>> {};

template<concepts::typelist REG_GROUPS>
inline constexpr auto group_address_array_v = group_address_array<REG_GROUPS>::value;

template<concepts::typelist REG_GROUPS>
struct group_size_array;

template<concepts::typelist... REG_GROUPs>
struct group_size_array<typelist<REG_GROUPs...>>
{
    static constexpr std::size_t size = sizeof...(REG_GROUPs);
    using value_type = std::array<std::size_t, size>;
    static constexpr value_type value = {{count_v<REG_GROUPs> ...}};
};

template<concepts::typelist REG_GROUPS>
inline constexpr auto group_size_array_v = group_size_array<REG_GROUPS>::value;


namespace internal
{
template<concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
struct reset_elements;

template<concepts::reg... REGs, std::unsigned_integral ELEMENT>
struct reset_elements<typelist<REGs...>, ELEMENT>
{
    static constexpr std::array<ELEMENT, element_count_v<typelist<REGs...>, ELEMENT>> value = [] {
        std::array<ELEMENT, element_count_v<typelist<REGs...>, ELEMENT>> elements{};
        (storePart<REGs>(static_cast<get_datatype_t<REGs>>(get_reset_value_v<REGs>), elements.data() + element_offset_v<REGs, typelist<REGs...>, ELEMENT>), ...);
        return elements;
    }();
};
} // namespace internal

template<concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT = internal::default_element_t<REGISTERS>>
struct reset_value_array {
    using value_type = std::remove_const_t<decltype(internal::reset_elements<REGISTERS, ELEMENT>::value)>;
    static constexpr value_type value = internal::reset_elements<REGISTERS, ELEMENT>::value;
};

template<concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT = internal::default_element_t<REGISTERS>>
inline constexpr auto reset_value_array_v = reset_value_array<REGISTERS, ELEMENT>::value;


template<concepts::content T>
inline constexpr auto getContent(get_datatype_t<get_register_t<T>> registerValue) noexcept
requires (get_register_count_v<get_register_t<T>> == 1U)
{
    static_assert(!is_writeonly_v<T>, "Content cannot be read");
    return internal::toContentValue<T>(internal::readContent<T, typelist<get_register_t<T>>>(&registerValue));
}

// whether any of the contents is not zero
template<concepts::content CONTENT, concepts::content... CONTENTs>
inline constexpr bool anyOf(get_datatype_t<get_register_t<CONTENT>> registerValue) noexcept
{
    static_assert((std::is_same_v<get_register_t<CONTENTs>, get_register_t<CONTENT>> && ...),
                  "contents must be in the same register");
    return (registerValue & (get_mask_v<CONTENT> | ... | get_mask_v<CONTENTs>)) != 0U;
}

template<concepts::content T, concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
inline constexpr auto getContent(const ELEMENT* elements) noexcept
{
    static_assert(internal::all_datatypes_are_same_v<REGISTERS>, "registers must be of the same datatype");
    static_assert(!is_writeonly_v<T>, "Content cannot be read");
    return internal::toContentValue<T>(internal::readContent<T, REGISTERS>(elements));
}

template<concepts::multireg_content T, concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
inline constexpr auto getContent(const ELEMENT* elements) noexcept
{
    static_assert(!is_writeonly_v<T>, "Content cannot be read");
    return internal::toContentValue<T>(internal::multireg_access<REGISTERS, base_content_t<T>, ELEMENT>::getContent(elements));
}

template<concepts::content T>
inline constexpr void setContent(get_value_type_t<T> value, std::remove_const_t<get_datatype_t<get_register_t<T>>>& registerValue) noexcept
requires (get_register_count_v<get_register_t<T>> == 1U)
{
    static_assert(!is_readonly_v<T>, "Content cannot be written");
    using raw_type = internal::register_value_t<get_register_t<T>>;
    internal::writeContent<T, typelist<get_register_t<T>>>(static_cast<raw_type>(value), &registerValue);
}

template<concepts::content T, concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
inline constexpr void setContent(get_value_type_t<T> value, ELEMENT* elements) noexcept
{
    static_assert(!is_readonly_v<T>, "Content cannot be written");
    using raw_type = internal::register_value_t<get_register_t<T>>;
    internal::writeContent<T, REGISTERS>(static_cast<raw_type>(value), elements);
}

template<concepts::multireg_content T, concepts::reg_list REGISTERS, std::unsigned_integral ELEMENT>
inline constexpr void setContent(get_value_type_t<T> value, ELEMENT* elements) noexcept
{
    static_assert(!is_readonly_v<T>, "Content cannot be written");
    internal::multireg_access<REGISTERS, base_content_t<T>, ELEMENT>::setContent(static_cast<get_datatype_t<T>>(value), elements);
}

} // namespace mtl
