/*
 * Copyright (c) 2025 Alexander Wachter
 * Copyright (c) 2026 Leica Geosystems AG
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "Typelist.hpp"
#include "TypelistAlgorithms.hpp"
#include "Utils.hpp"
#include "RegisterTraits.hpp"
#include "RegisterAttributes.hpp"
#include <array>
#include <span>
#include <limits>
#include <type_traits>
#include <concepts>
#include <utility>

namespace mtl {

template<std::unsigned_integral ADDRESS_TYPE, ADDRESS_TYPE VALUE, concepts::byte_order ORDER = big_endian>
struct address : std::integral_constant<ADDRESS_TYPE, VALUE> {};

template<typename>
struct is_address : std::false_type {};

template<std::unsigned_integral ADDRESS_TYPE, ADDRESS_TYPE VALUE, concepts::byte_order ORDER>
struct is_address<address<ADDRESS_TYPE, VALUE, ORDER>> : std::true_type {};

template<std::unsigned_integral ADDRESS_TYPE, ADDRESS_TYPE VALUE, concepts::byte_order ORDER>
struct get_byte_order<address<ADDRESS_TYPE, VALUE, ORDER>> : std::type_identity<ORDER> {};

template<typename T>
inline constexpr bool is_address_v = is_address<T>::value;
namespace concepts
{
template<typename T>
concept address = is_address_v<T>;
} // namespace concepts

template<concepts::address T>
inline constexpr typename T::value_type address_v = T::value;

template<concepts::address T>
using address_value_t = typename T::value_type;

template<std::integral T>
struct datatype : std::type_identity<T> {};

template<typename T>
struct is_datatype : std::false_type {};

template<std::integral T>
struct is_datatype<datatype<T>> : std::true_type {};

template<typename T>
inline constexpr bool is_datatype_v = is_datatype<T>::value;

namespace concepts
{
template<typename T>
concept datatype = is_datatype_v<T>;
} // namespace concepts

template<concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct reg {};

template<typename>
struct is_reg : std::false_type {};

template<concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct is_reg<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>> : std::true_type {};

template<typename T>
inline constexpr bool is_reg_v = is_reg<T>::value;

namespace concepts {
template<typename T>
concept reg = is_reg_v<T>;
template<typename T>
concept reg_list = is_typelist_v<T> && all_of_v<T, is_reg>;
} // namespace concepts

template<concepts::reg... REGISTERs>
using register_list = typelist<REGISTERs...>;

template<concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct get_address<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>> : std::type_identity<ADDRESS> {};

template<concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct get_width<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>> : std::type_identity<width<sizeof(typename DATATYPE::type) * 8U * get_register_count_v<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>>>> {};

template<concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct get_attributes<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>> : std::type_identity<typelist<ATTRIBUTEs...>> {};

template<concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct get_datatype<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>> : DATATYPE {};

template<concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct get_byte_order<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>>
    : std::type_identity<std::conditional_t<has_a_v<typelist<ATTRIBUTEs...>, little_endian>, little_endian, big_endian>> {};

template<template<typename> typename PREDICATE, concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct any_of_attributes<PREDICATE, reg<ADDRESS, DATATYPE, ATTRIBUTEs...>> : any_of<typelist<ATTRIBUTEs...>, PREDICATE> {};

template<template<typename> typename PREDICATE, concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct get_attribute<PREDICATE, reg<ADDRESS, DATATYPE, ATTRIBUTEs...>> : find_if<typelist<ATTRIBUTEs...>, PREDICATE> {};

template<concepts::reg REGISTER, concepts::content_attribute... ATTRIBUTEs>
struct content {};

template<typename>
struct is_content : std::false_type {};

template<concepts::reg REGISTER,  concepts::content_attribute... ATTRIBUTEs>
struct is_content<content<REGISTER, ATTRIBUTEs...>> : std::true_type {};

template<typename T>
inline constexpr bool is_content_v = is_content<T>::value;

namespace concepts {
template<typename T>
concept content = is_content_v<T>;
} // namespace concepts

template<concepts::reg REGISTER, concepts::content_attribute... ATTRIBUTEs>
struct get_register<content<REGISTER, ATTRIBUTEs...>> : std::type_identity<REGISTER> {};

template<concepts::reg REGISTER, concepts::content_attribute... ATTRIBUTEs>
struct get_address<content<REGISTER, ATTRIBUTEs...>> : get_address_t<REGISTER> {};

template<concepts::reg REGISTER, concepts::content_attribute... ATTRIBUTEs>
struct get_byte_order<content<REGISTER, ATTRIBUTEs...>> : get_byte_order<REGISTER> {};

template<concepts::reg REGISTER, concepts::content_attribute... ATTRIBUTEs>
struct get_attributes<content<REGISTER, ATTRIBUTEs...>> : std::type_identity<typelist<ATTRIBUTEs...>> {};

template<concepts::content CONTENT>
struct get_datatype<CONTENT>
{
    static constexpr auto width = get_width_v<CONTENT>;
    using type = std::conditional_t<has_a_v<get_attributes_t<CONTENT>, sign>, width_to_int_t<width>, width_to_uint_t<width>>;
};

template<template<typename> typename PREDICATE, concepts::reg REGISTER, concepts::content_attribute... ATTRIBUTEs>
struct any_of_attributes<PREDICATE, content<REGISTER, ATTRIBUTEs...>> : any_of<typelist<ATTRIBUTEs...>, PREDICATE>{};

template<template<typename> typename PREDICATE, concepts::reg REGISTER, concepts::content_attribute... ATTRIBUTEs>
struct get_attribute<PREDICATE, content<REGISTER, ATTRIBUTEs...>> : find_if<typelist<ATTRIBUTEs...>, PREDICATE> {};

template<concepts::reg REGISTER, concepts::content_attribute... ATTRIBUTEs>
struct is_readonly<content<REGISTER, ATTRIBUTEs...>> : std::bool_constant<has_a_v<typelist<ATTRIBUTEs...>, readonly> || is_readonly_v<REGISTER>> {};

template<concepts::reg REGISTER, concepts::content_attribute... ATTRIBUTEs>
struct is_writeonly<content<REGISTER, ATTRIBUTEs...>> : std::bool_constant<has_a_v<typelist<ATTRIBUTEs...>, writeonly> || is_writeonly_v<REGISTER>> {};

template<template<typename> typename PREDICATE, concepts::content... CONTENTs>
struct any_of_attributes<PREDICATE, typelist<CONTENTs...>> : std::bool_constant<(any_of_attributes_v<PREDICATE, CONTENTs> || ...)> {};

template<typename T>
struct is_content_list : std::false_type {};

template<concepts::typelist T>
struct is_content_list<T> : std::bool_constant<all_of_v<T, is_content>> {};

template<typename T>
inline constexpr bool is_content_list_v = is_content_list<T>::value;

namespace concepts {
template<typename T>
concept content_list = is_content_list_v<T>;
} // namespace concepts

template<concepts::content... CONTENTs>
struct get_width<typelist<CONTENTs...>> : std::type_identity<width<(get_width_v<CONTENTs> + ...)>> {};

template<concepts::content... CONTENTs>
struct get_datatype<typelist<CONTENTs...>> : std::type_identity<width_to_uint_t<(get_width_v<CONTENTs> + ...)>> {};

template<concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct multireg_content {};

template<typename>
struct is_multireg_content : std::false_type {};

template<concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct is_multireg_content<multireg_content<CONTENT_LIST, ATTRIBUTEs...>> : std::true_type {};

template<typename T>
inline constexpr bool is_multireg_content_v = is_multireg_content<T>::value;

template<typename T>
struct is_any_content : std::bool_constant<is_content_v<T> || is_multireg_content_v<T>> {};

template<typename T>
inline constexpr bool is_any_content_v = is_any_content<T>::value;

namespace concepts {
template<typename T>
concept multireg_content = is_multireg_content_v<T>;

template<typename T>
concept any_content = is_any_content_v<T>;

template<typename T>
concept any_content_list = is_typelist_v<T> && all_of_v<T, is_any_content>;
} // namespace concepts


template<concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct get_width<multireg_content<CONTENT_LIST, ATTRIBUTEs...>> : width<get_width_v<CONTENT_LIST>> {};

template<concepts::content... CONTENTs>
struct get_register<typelist<CONTENTs...>> {
    using type = transform_t<typelist<CONTENTs...>, get_register>;
};

template<concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct get_register<multireg_content<CONTENT_LIST, ATTRIBUTEs...>> {
    using type = get_register_t<CONTENT_LIST>;
};

template<concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct base_content<multireg_content<CONTENT_LIST, ATTRIBUTEs...>> : std::type_identity<CONTENT_LIST> {};

template<concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct get_datatype<multireg_content<CONTENT_LIST, ATTRIBUTEs...>>
{
    static constexpr auto width = get_width_v<CONTENT_LIST>;
    using type = std::conditional_t<has_a_v<typelist<ATTRIBUTEs...>, sign>, width_to_int_t<width>, width_to_uint_t<width>>;
};

template<concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct get_attributes<multireg_content<CONTENT_LIST, ATTRIBUTEs...>> : std::type_identity<typelist<ATTRIBUTEs...>> {};

template<template<typename> typename PREDICATE, concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct any_of_attributes<PREDICATE, multireg_content<CONTENT_LIST, ATTRIBUTEs...>> :
    std::bool_constant<any_of_v<typelist<ATTRIBUTEs...>, PREDICATE> || any_of_attributes_v<PREDICATE, CONTENT_LIST>> {};

template<template<typename> typename PREDICATE, concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct get_attribute<PREDICATE, multireg_content<CONTENT_LIST, ATTRIBUTEs...>> : find_if<typelist<ATTRIBUTEs...>, PREDICATE> {};

template<concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct is_readonly<multireg_content<CONTENT_LIST, ATTRIBUTEs...>> : std::bool_constant<has_a_v<typelist<ATTRIBUTEs...>, readonly> || any_of_v<CONTENT_LIST, is_readonly>> {};

template<concepts::content_list CONTENT_LIST, concepts::content_attribute... ATTRIBUTEs>
struct is_writeonly<multireg_content<CONTENT_LIST, ATTRIBUTEs...>> : std::bool_constant<has_a_v<typelist<ATTRIBUTEs...>, writeonly> || any_of_v<CONTENT_LIST, is_writeonly>> {};

namespace internal
{

template<std::size_t OFFSET, concepts::address START_ADDR, concepts::datatype DATATYPE, concepts::reg_attribute_list ATTRIBUTES>
struct reg_builder;

template<std::size_t OFFSET, concepts::address START_ADDR, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs>
struct reg_builder<OFFSET, START_ADDR, DATATYPE, typelist<ATTRIBUTEs...>>
{
    using type = reg<address<address_value_t<START_ADDR>, (address_v<START_ADDR> + OFFSET), get_byte_order_t<START_ADDR>>, DATATYPE, ATTRIBUTEs...>;
};

template<std::size_t OFFSET, concepts::address START_ADDR, concepts::datatype DATATYPE, concepts::reg_attribute_list ATTRIBUTES>
using reg_builder_t = typename reg_builder<OFFSET, START_ADDR, DATATYPE, ATTRIBUTES>::type;

struct bit_range {
    std::size_t offset;
    std::size_t width;
};

inline constexpr bit_range bitsInRegister(std::size_t index, std::size_t registerBits, std::size_t rangeOffset, std::size_t rangeWidth) noexcept
{
    const std::size_t begin = index * registerBits;
    const std::size_t low = (rangeOffset > begin) ? rangeOffset : begin;
    const std::size_t high = ((rangeOffset + rangeWidth) < (begin + registerBits)) ? (rangeOffset + rangeWidth) : (begin + registerBits);
    return (low < high) ? bit_range{.offset = low - begin, .width = high - low} : bit_range{.offset = 0U, .width = 0U};
}

template<std::size_t INDEX, std::size_t REGISTER_BITS, std::size_t OFFSET, std::size_t WIDTH>
inline constexpr bit_range bits_in_register_v = bitsInRegister(INDEX, REGISTER_BITS, OFFSET, WIDTH);

template<typename ATTRIBUTE>
struct is_bit_range : std::false_type {};

template<template<concepts::offset, concepts::width> typename ATTRIBUTE, concepts::offset OFFSET, concepts::width WIDTH>
struct is_bit_range<ATTRIBUTE<OFFSET, WIDTH>> : std::true_type {};

template<typename ATTRIBUTE>
inline constexpr bool is_bit_range_v = is_bit_range<ATTRIBUTE>::value;

template<concepts::reg_attribute ATTRIBUTE>
struct is_generated_per_register
    : std::bool_constant<is_register_count_attribute<ATTRIBUTE>::value || is_reset_value_attribute<ATTRIBUTE>::value || is_bit_range_v<ATTRIBUTE>
                         || std::is_same_v<ATTRIBUTE, big_endian> || std::is_same_v<ATTRIBUTE, little_endian>> {};

template<std::size_t INDEX, concepts::datatype DATATYPE, concepts::reg_attribute ATTRIBUTE>
struct generate_for_register
{
    using type = typelist<>;
};

template<std::size_t INDEX, concepts::datatype DATATYPE, concepts::reg_attribute ATTRIBUTE>
using generate_for_register_t = typename generate_for_register<INDEX, DATATYPE, ATTRIBUTE>::type;

template<std::size_t INDEX, concepts::datatype DATATYPE, std::integral auto VALUE>
struct generate_for_register<INDEX, DATATYPE, reset_value<VALUE>>
{
    using type = typelist<reset_value<static_cast<typename DATATYPE::type>(static_cast<std::uintmax_t>(VALUE) >> (INDEX * sizeof(typename DATATYPE::type) * 8U))>>;
};

template<std::size_t INDEX, concepts::datatype DATATYPE,
         template<concepts::offset, concepts::width> typename ATTRIBUTE, concepts::offset OFFSET, concepts::width WIDTH>
struct generate_for_register<INDEX, DATATYPE, ATTRIBUTE<OFFSET, WIDTH>>
{
    static constexpr bit_range bits = bits_in_register_v<INDEX, sizeof(typename DATATYPE::type) * 8U, OFFSET::value, WIDTH::value>;
    using type = std::conditional_t<(bits.width > 0U), typelist<ATTRIBUTE<offset<bits.offset>, width<bits.width>>>, typelist<>>;
};

template<std::size_t INDEX, concepts::datatype DATATYPE>
struct generate_for_register<INDEX, DATATYPE, big_endian>
{
    using type = std::conditional_t<(sizeof(typename DATATYPE::type) > 1U), typelist<big_endian>, typelist<>>;
};

template<std::size_t INDEX, concepts::datatype DATATYPE>
struct generate_for_register<INDEX, DATATYPE, little_endian>
{
    using type = std::conditional_t<(sizeof(typename DATATYPE::type) > 1U), typelist<little_endian>, typelist<>>;
};

template<concepts::reg REG, std::size_t INDEX>
struct register_at;

template<concepts::reg REG, std::size_t INDEX>
using register_at_t = typename register_at<REG, INDEX>::type;

template<concepts::address ADDRESS, concepts::datatype DATATYPE, concepts::reg_attribute... ATTRIBUTEs, std::size_t INDEX>
struct register_at<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>, INDEX>
{
    using type = reg_builder_t<is_big_endian_v<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>> ? (get_register_count_v<reg<ADDRESS, DATATYPE, ATTRIBUTEs...>> - 1U - INDEX) : INDEX,
                               ADDRESS, DATATYPE,
                               concat_t<remove_if_t<typelist<ATTRIBUTEs...>, is_generated_per_register>,
                                        generate_for_register_t<INDEX, DATATYPE, ATTRIBUTEs>...>>;
};

template<concepts::reg REG, std::size_t OFFSET, std::size_t WIDTH, typename INDICES>
struct registers_in_range;

template<concepts::reg REG, std::size_t OFFSET, std::size_t WIDTH, typename INDICES>
using registers_in_range_t = typename registers_in_range<REG, OFFSET, WIDTH, INDICES>::type;

template<concepts::reg REG, std::size_t OFFSET, std::size_t WIDTH, std::size_t... INDICEs>
struct registers_in_range<REG, OFFSET, WIDTH, std::index_sequence<INDICEs...>>
{
    using type = concat_t<std::conditional_t<(bits_in_register_v<INDICEs, get_width_v<REG> / sizeof...(INDICEs), OFFSET, WIDTH>.width > 0U),
                                             typelist<register_at_t<REG, INDICEs>>,
                                             typelist<>>...>;
};

template<concepts::reg REG, std::size_t OFFSET, std::size_t WIDTH>
struct registers_in_range<REG, OFFSET, WIDTH, std::index_sequence<0U>>
{
    using type = typelist<REG>;
};

template<concepts::reg REG>
struct has_valid_order
    : std::bool_constant<!(has_a_v<get_attributes_t<REG>, big_endian> && has_a_v<get_attributes_t<REG>, little_endian>)
                         && ((get_register_count_v<REG> > 1U)
                                 ? (has_a_v<get_attributes_t<REG>, big_endian> || has_a_v<get_attributes_t<REG>, little_endian>)
                                 : ((sizeof(get_datatype_t<REG>) > 1U)
                                    || (!has_a_v<get_attributes_t<REG>, big_endian> && !has_a_v<get_attributes_t<REG>, little_endian>)))> {};

template<concepts::reg REG>
inline constexpr bool has_valid_order_v = has_valid_order<REG>::value;

template<typename>
struct linearize_content;

template<typename T>
using linearize_content_t = typename linearize_content<T>::type;

template<>
struct linearize_content<typelist<>>
{
    using type = typelist<>;
};

template<concepts::content FIRST, typename... RESTs>
struct linearize_content<typelist<FIRST, RESTs...>>
{
    using type = prepend_t<FIRST, linearize_content_t<typelist<RESTs...>>>;
};

template<concepts::multireg_content FIRST, typename... RESTs>
struct linearize_content<typelist<FIRST, RESTs...>>
{
    using type = concat_t<base_content_t<FIRST>, linearize_content_t<typelist<RESTs...>>>;
};

} // namespace internal

template<concepts::reg REG, std::size_t OFFSET = 0U, std::size_t WIDTH = get_width_v<REG>>
struct expand_register
{
    static_assert(get_register_count_v<REG> > 0U, "a register needs a register_count of at least 1");
    static_assert(internal::has_valid_order_v<REG>, "a register with a register_count above 1 needs big_endian or little_endian, an 8 bit register with register_count 1 neither");
    static_assert((OFFSET + WIDTH) <= get_width_v<REG>, "the range exceeds the register");

    using type = internal::registers_in_range_t<REG, OFFSET, WIDTH, std::make_index_sequence<get_register_count_v<REG>>>;
};

template<concepts::reg REG, std::size_t OFFSET = 0U, std::size_t WIDTH = get_width_v<REG>>
using expand_register_t = typename expand_register<REG, OFFSET, WIDTH>::type;

template<concepts::reg_list LIST>
struct expand_registers;

template<concepts::reg_list LIST>
using expand_registers_t = typename expand_registers<LIST>::type;

template<concepts::reg... REGs>
struct expand_registers<typelist<REGs...>>
{
    using type = concat_t<expand_register_t<REGs>...>;
};

namespace internal
{
template<concepts::reg REG1, concepts::reg REG2>
struct address_lt : std::bool_constant<(get_address_v<REG1> < get_address_v<REG2>)> {};

template<concepts::content CONTENT>
struct touched_registers
{
    using type = expand_register_t<get_register_t<CONTENT>, get_offset_v<CONTENT>, get_width_v<CONTENT>>;
};

template<concepts::content CONTENT>
using touched_registers_t = typename touched_registers<CONTENT>::type;

template<concepts::content_list CONTENTS>
struct registers_of_contents;

template<concepts::content_list CONTENTS>
using registers_of_contents_t = typename registers_of_contents<CONTENTS>::type;

template<concepts::content... CONTENTs>
struct registers_of_contents<typelist<CONTENTs...>>
{
    using type = concat_t<touched_registers_t<CONTENTs>...>;
};
} // namespace internal

template<typename>
struct get_register_list;

template<typename T>
using get_register_list_t = typename get_register_list<T>::type;

template<concepts::reg_list REGISTERS>
struct get_register_list<REGISTERS>
{
    using type = sort_t<unique_t<expand_registers_t<REGISTERS>>, internal::address_lt>;
};

template<concepts::any_content_list CONTENTS>
struct get_register_list<CONTENTS>
{
    using type = sort_t<unique_t<internal::registers_of_contents_t<internal::linearize_content_t<CONTENTS>>>, internal::address_lt>;
};


template<typename>
struct address_list;

template<typename T>
using address_list_t = typename address_list<T>::type;

template<concepts::reg_list REGISTERS>
struct address_list<REGISTERS>
{
    using type = transform_t<REGISTERS, get_address>;
};

template<concepts::content_list CONTENT>
struct address_list<CONTENT>
{
    using type = address_list_t<get_register_list_t<CONTENT>>;
};

namespace concepts {
template<typename T>
concept address_list = is_typelist_v<T> && all_of_v<T, is_address>;
} // namespace concepts


namespace internal {

template<concepts::address_list ADDRESSES>
struct all_address_datatypes_are_same
{
    using address_type = address_value_t<front_t<ADDRESSES>>;

    template<typename T> struct same_type : std::is_same<address_value_t<T>, address_type> {};
    static constexpr bool value = all_of_v<ADDRESSES, same_type>;
};

template<concepts::address_list ADDRESSES>
inline constexpr bool all_address_datatypes_are_same_v = all_address_datatypes_are_same<ADDRESSES>::value;

} // namespace internal

template<concepts::address_list ADDRESSES>
struct address_datatype
{
    static_assert(internal::all_address_datatypes_are_same_v<ADDRESSES>, "the addresses of one access must have the same data type");
    using type = address_value_t<front_t<ADDRESSES>>;
};

template<concepts::address_list ADDRESSES>
using address_datatype_t = typename address_datatype<ADDRESSES>::type;

template<concepts::any_content... CONTENTs>
using content_list = typelist<CONTENTs...>;

} // namespace mtl
