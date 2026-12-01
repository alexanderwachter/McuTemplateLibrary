/*
 * Copyright (c) 2025 Alexander Wachter
 * Copyright (c) 2026 Leica Geosystems AG
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

namespace mtl {

template<typename>
struct get_register;

template<typename T>
using get_register_t = typename get_register<T>::type;

template<typename>
struct get_address;

template<typename T>
using get_address_t = typename get_address<T>::type;

template<typename T>
inline constexpr typename get_address_t<T>::value_type get_address_v = get_address_t<T>::value;

template<typename>
struct get_byte_order;

template<typename T>
using get_byte_order_t = typename get_byte_order<T>::type;

template<typename>
struct get_datatype;

template<typename T>
using get_datatype_t = typename get_datatype<T>::type;

template<typename>
struct get_attributes;

template<typename T>
using get_attributes_t = typename get_attributes<T>::type;

template<typename>
struct base_content;

template<typename T>
using base_content_t = typename base_content<T>::type;

} // namespace mtl
