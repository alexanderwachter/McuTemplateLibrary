/*
 * Copyright (c) 2025 Alexander Wachter
 * Copyright (c) 2026 Leica Geosystems AG
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "Typelist.hpp"
#include "TypelistAlgorithms.hpp"
#include "RegisterTraits.hpp"

#include <type_traits>
#include <concepts>

namespace mtl
{
template<std::size_t OFFSET>
struct offset : std::integral_constant<std::size_t, OFFSET> {};

template<std::size_t WIDTH>
struct width : std::integral_constant<std::size_t, WIDTH> {};

template<std::integral auto VALUE>
struct reset_value : std::integral_constant<decltype(VALUE), VALUE> {};

template<auto VALUE>
struct minimum : std::integral_constant<decltype(VALUE), VALUE> {};

template<auto VALUE>
struct maximum : std::integral_constant<decltype(VALUE), VALUE> {};

struct sign {};
struct readonly {};
struct writeonly {};

template<typename T>
struct is_reg_attribute : std::false_type {};

template<typename T>
inline constexpr bool is_reg_attribute_v = is_reg_attribute<T>::value;

template<typename T>
struct is_content_attribute : std::false_type {};

template<typename T>
inline constexpr bool is_content_attribute_v = is_content_attribute<T>::value;
namespace concepts
{
template<typename T>
concept reg_attribute = is_reg_attribute_v<T>;

template<typename T>
concept content_attribute = is_content_attribute_v<T>;

template<typename T>
concept reg_attribute_list = is_typelist_v<T> && all_of_v<T, is_reg_attribute>;

template<typename T>
concept content_attribute_list = is_typelist_v<T> && all_of_v<T, is_content_attribute>;
} // namespace concepts

template<template<typename> typename PREDICATE, typename T>
struct any_of_attributes : std::false_type {};

template<template<typename> typename PREDICATE, typename T>
inline constexpr bool any_of_attributes_v = any_of_attributes<PREDICATE, T>::value;

template<template<typename> typename PREDICATE, typename T>
struct get_attribute : std::type_identity<nil_type> {};
template<template<typename> typename PREDICATE, typename T>
using get_attribute_t = typename get_attribute<PREDICATE, T>::type;

namespace internal
{
template<typename TYPE>
struct is_a{
    template<typename T>
    using predicate = std::is_same<T, TYPE>;
};

} // namespace internal

template<std::size_t OFFSET>
struct is_content_attribute<offset<OFFSET>> : std::true_type {};

template<std::size_t WIDTH>
struct is_content_attribute<width<WIDTH>> : std::true_type {};

template<std::integral auto VALUE>
struct is_reg_attribute<reset_value<VALUE>> : std::true_type {};

template<auto VALUE>
struct is_content_attribute<minimum<VALUE>> : std::true_type {};

template<auto VALUE>
struct is_content_attribute<maximum<VALUE>> : std::true_type {};

template<>
struct is_content_attribute<sign> : std::true_type {};

template<>
struct is_reg_attribute<readonly> : std::true_type {};

template<>
struct is_reg_attribute<writeonly> : std::true_type {};

template<>
struct is_content_attribute<readonly> : std::true_type {};

template<>
struct is_content_attribute<writeonly> : std::true_type {};


template<concepts::content_attribute T>
struct is_offset_attribute : std::false_type {};

template <std::size_t VALUE>
struct is_offset_attribute<offset<VALUE>> : std::true_type {};

template<concepts::content_attribute T>
inline constexpr bool is_offset_attribute_v = is_offset_attribute<T>::value;

template<typename T>
using has_offset = any_of_attributes<is_offset_attribute, T>;

template<typename T>
inline constexpr bool has_offset_v = has_offset<T>::value;

template<typename T>
struct get_offset : std::conditional_t<has_offset_v<T>, get_attribute<is_offset_attribute, T>, offset<0U>> {};

template<typename T>
using get_offset_t = typename get_offset<T>::type;

template<typename T>
inline constexpr typename get_offset_t<T>::value_type get_offset_v = get_offset_t<T>::value;

template<concepts::content_attribute T>
struct is_width_attribute : std::false_type {};

template <std::size_t VALUE>
struct is_width_attribute<width<VALUE>> : std::true_type {};

template<concepts::content_attribute T>
inline constexpr bool is_width_attribute_v = is_width_attribute<T>::value;

template<typename T>
using has_width = any_of_attributes<is_width_attribute, T>;

template<typename T>
inline constexpr bool has_width_v = has_width<T>::value;

template<typename T>
struct get_width;

template<typename T>
using get_width_t = typename get_width<T>::type;

template<typename T>
struct get_width : std::conditional_t<has_width_v<T>, get_attribute<is_width_attribute, T>,get_width_t<get_register_t<T>>> {};

template<typename T>
inline constexpr typename get_width_t<T>::value_type get_width_v = get_width_t<T>::value;

template<concepts::reg_attribute T>
struct is_reset_value_attribute : std::false_type {};

template <std::integral auto VALUE>
struct is_reset_value_attribute<reset_value<VALUE>> : std::true_type {};

template<typename T>
using has_reset_value = any_of_attributes<is_reset_value_attribute, T>;

template<typename T>
inline constexpr bool has_reset_value_v = has_reset_value<T>::value;

template<typename T>
struct get_reset_value : std::conditional_t<has_reset_value_v<T>, get_attribute<is_reset_value_attribute, T>,reset_value<0U>> {};

template<typename T>
using get_reset_value_t = typename get_reset_value<T>::type;

template<typename T>
inline constexpr auto get_reset_value_v = get_reset_value_t<T>::value;

template<concepts::content_attribute T>
struct is_minimum_attribute : std::false_type {};

template <auto VALUE>
struct is_minimum_attribute<minimum<VALUE>> : std::true_type {};

template<typename T>
using has_minimum = any_of_attributes<is_minimum_attribute, T>;

template<typename T>
inline constexpr bool has_minimum_v = has_minimum<T>::value;

template<typename T>
struct get_minimum : get_attribute<is_minimum_attribute, T> {};

template<typename T>
using get_minimum_t = typename get_minimum<T>::type;

template<typename T>
inline constexpr auto get_minimum_v = get_minimum_t<T>::value;

template<concepts::content_attribute T>
struct is_maximum_attribute : std::false_type {};

template <auto VALUE>
struct is_maximum_attribute<maximum<VALUE>> : std::true_type {};

template<typename T>
using has_maximum = any_of_attributes<is_maximum_attribute, T>;

template<typename T>
inline constexpr bool has_maximum_v = has_maximum<T>::value;

template<typename T>
struct get_maximum : get_attribute<is_maximum_attribute, T> {};

template<typename T>
using get_maximum_t = typename get_maximum<T>::type;

template<typename T>
inline constexpr auto get_maximum_v = get_maximum_t<T>::value;

template<typename T>
using is_signed = any_of_attributes<internal::is_a<sign>::predicate, T>;

template<typename T>
inline constexpr bool is_signed_v = is_signed<T>::value;

template<typename T>
struct is_readonly : any_of_attributes<internal::is_a<readonly>::predicate, T> {};

template<typename T>
inline constexpr bool is_readonly_v = is_readonly<T>::value;

template<typename T>
struct is_writeonly : any_of_attributes<internal::is_a<writeonly>::predicate, T> {};

template<typename T>
inline constexpr bool is_writeonly_v = is_writeonly<T>::value;

template<std::size_t COUNT>
struct register_count : std::integral_constant<std::size_t, COUNT> {};

struct big_endian {};
struct little_endian {};

template<std::size_t COUNT>
struct is_reg_attribute<register_count<COUNT>> : std::true_type {};

template<>
struct is_reg_attribute<big_endian> : std::true_type {};

template<>
struct is_reg_attribute<little_endian> : std::true_type {};

template<concepts::reg_attribute T>
struct is_register_count_attribute : std::false_type {};

template<std::size_t COUNT>
struct is_register_count_attribute<register_count<COUNT>> : std::true_type {};

template<typename T>
using has_register_count = any_of_attributes<is_register_count_attribute, T>;

template<typename T>
inline constexpr bool has_register_count_v = has_register_count<T>::value;

template<typename T>
struct get_register_count : std::conditional_t<has_register_count_v<T>, get_attribute<is_register_count_attribute, T>,register_count<1U>> {};

template<typename T>
using get_register_count_t = typename get_register_count<T>::type;

template<typename T>
inline constexpr std::size_t get_register_count_v = get_register_count_t<T>::value;

template<typename T>
using is_big_endian = std::is_same<get_byte_order_t<T>, big_endian>;

template<typename T>
inline constexpr bool is_big_endian_v = is_big_endian<T>::value;

template<typename T>
using is_little_endian = std::is_same<get_byte_order_t<T>, little_endian>;

template<typename T>
inline constexpr bool is_little_endian_v = is_little_endian<T>::value;

namespace concepts
{
template<typename T>
concept byte_order = std::same_as<T, big_endian> || std::same_as<T, little_endian>;
template<typename T>
concept offset = is_offset_attribute_v<T>;
template<typename T>
concept width = is_width_attribute_v<T>;
} // namespace concepts

template<concepts::offset OFFSET, concepts::width WIDTH>
struct reserved {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct is_reg_attribute<reserved<OFFSET, WIDTH>> : std::true_type {};

template<concepts::reg_attribute T>
struct is_reserved_attribute : std::false_type {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct is_reserved_attribute<reserved<OFFSET, WIDTH>> : std::true_type {};

template<typename T>
inline constexpr bool is_reserved_attribute_v = is_reserved_attribute<T>::value;

namespace concepts
{
template<typename T>
concept reserved_attribute = is_reserved_attribute_v<T>;
template<typename T>
concept reserved_list = is_typelist_v<T> && all_of_v<T, is_reserved_attribute>;
} // namespace concepts


template<typename T>
using has_reserved = any_of_attributes<is_reserved_attribute, T>;

template<typename T>
inline constexpr bool has_reserved_v = has_reserved<T>::value;

template<typename T>
struct get_reserved : filter<get_attributes_t<T>, is_reserved_attribute> {};

template<typename T>
using get_reserved_t = typename get_reserved<T>::type;

template<concepts::offset OFFSET, concepts::width WIDTH>
struct get_offset<reserved<OFFSET, WIDTH>> : std::type_identity<OFFSET> {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct get_width<reserved<OFFSET, WIDTH>> : std::type_identity<WIDTH> {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct cache_exclude {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct is_reg_attribute<cache_exclude<OFFSET, WIDTH>> : std::true_type {};

template<concepts::reg_attribute>
struct is_cache_exclude_attribute : std::false_type {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct is_cache_exclude_attribute<cache_exclude<OFFSET, WIDTH>> : std::true_type {};

template<concepts::reg_attribute T>
inline constexpr bool is_cache_exclude_attribute_v = is_cache_exclude_attribute<T>::value;

namespace concepts
{
template<typename T>
concept cache_exclude_attribute = is_cache_exclude_attribute_v<T>;
template<typename T>
concept cache_exclude_list = is_typelist_v<T> && all_of_v<T, is_cache_exclude_attribute>;
} // namespace concepts
template<typename T>
using has_cache_exclude = any_of_attributes<is_cache_exclude_attribute, T>;

template<typename T>
inline constexpr bool has_cache_exclude_v = has_cache_exclude<T>::value;

template<typename T>
struct get_cache_exclude : filter<get_attributes_t<T>, is_cache_exclude_attribute> {};

template<typename T>
using get_cache_exclude_t = typename get_cache_exclude<T>::type;

template<concepts::offset OFFSET, concepts::width WIDTH>
struct get_offset<cache_exclude<OFFSET, WIDTH>> : std::type_identity<OFFSET> {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct get_width<cache_exclude<OFFSET, WIDTH>> : std::type_identity<WIDTH> {};

// Bits whose reset value the register description cannot know, e.g. one a
// pin strap sets. A write must cover them, an update reads them first.
template<concepts::offset OFFSET, concepts::width WIDTH>
struct unknown_reset {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct is_reg_attribute<unknown_reset<OFFSET, WIDTH>> : std::true_type {};

template<concepts::reg_attribute>
struct is_unknown_reset_attribute : std::false_type {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct is_unknown_reset_attribute<unknown_reset<OFFSET, WIDTH>> : std::true_type {};

template<concepts::reg_attribute T>
inline constexpr bool is_unknown_reset_attribute_v = is_unknown_reset_attribute<T>::value;

namespace concepts
{
template<typename T>
concept unknown_reset_attribute = is_unknown_reset_attribute_v<T>;
template<typename T>
concept unknown_reset_list = is_typelist_v<T> && all_of_v<T, is_unknown_reset_attribute>;
} // namespace concepts
template<typename T>
using has_unknown_reset = any_of_attributes<is_unknown_reset_attribute, T>;

template<typename T>
inline constexpr bool has_unknown_reset_v = has_unknown_reset<T>::value;

template<typename T>
struct get_unknown_reset : filter<get_attributes_t<T>, is_unknown_reset_attribute> {};

template<typename T>
using get_unknown_reset_t = typename get_unknown_reset<T>::type;

template<concepts::offset OFFSET, concepts::width WIDTH>
struct get_offset<unknown_reset<OFFSET, WIDTH>> : std::type_identity<OFFSET> {};

template<concepts::offset OFFSET, concepts::width WIDTH>
struct get_width<unknown_reset<OFFSET, WIDTH>> : std::type_identity<WIDTH> {};


namespace concepts {
template<typename T>
concept enum_type = std::is_enum_v<T>;
} // namespace concepts

template<concepts::enum_type ENUM>
struct enum_type : std::type_identity<ENUM> {};

template<concepts::enum_type ENUM>
struct is_content_attribute<enum_type<ENUM>> : std::true_type {};

template<concepts::content_attribute T>
struct is_enum_type_attribute : std::false_type {};

template <concepts::enum_type ENUM>
struct is_enum_type_attribute<enum_type<ENUM>> : std::true_type {};

template<typename T>
using has_enum_type = any_of_attributes<is_enum_type_attribute, T>;

template<typename T>
inline constexpr bool has_enum_type_v = has_enum_type<T>::value;

template<typename T>
struct get_enum_type : get_attribute<is_enum_type_attribute, T> {};

template<typename T>
using get_enum_type_t = typename get_enum_type<T>::type::type;

template<typename T>
struct get_value_type : get_datatype<T> {};

template<typename T>
requires (has_enum_type_v<T>)
struct get_value_type<T> : std::type_identity<get_enum_type_t<T>> {};

template<typename T>
using get_value_type_t = typename get_value_type<T>::type;

} // namespace mtl
