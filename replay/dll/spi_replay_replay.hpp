/*

    Sartorial Programming Interface (SPI) runtime libraries
    Copyright (C) 2012-2023 Sartorial Programming Ltd.

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Lesser General Public
    License as published by the Free Software Foundation; either
    version 2.1 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public
    License along with this library; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301
    USA

*/

#ifndef _SPI_REPLAY_REPLAY_HPP_
#define _SPI_REPLAY_REPLAY_HPP_

/**
****************************************************************************
* Header file: spi_replay_replay.hpp
****************************************************************************
*/

#include "spi_replay_replay_classes.hpp"

SPI_REPLAY_BEGIN_NAMESPACE

/**
****************************************************************************
* DEPRECATED.
*
* @param rm
****************************************************************************
*/
REPLAY_IMPORT
std::string MapClassName(
    const ReplayMapConstSP& rm);

/**
****************************************************************************
* DEPRECATED.
*
* @param rm
****************************************************************************
*/
REPLAY_IMPORT
std::vector<std::string> MapFieldNames(
    const ReplayMapConstSP& rm);

/**
****************************************************************************
* DEPRECATED.
*
* @param rm
****************************************************************************
*/
REPLAY_IMPORT
int MapRef(
    const ReplayMapConstSP& rm);

/**
****************************************************************************
* DEPRECATED.
*
* Returns the value and the value type for a name in a Map.
*
* Sometimes the same primitive type is returned for different value types -
* hence the need to return the value type to distinguish.
*
* @param rm
* @param name
*
* @output value
* @output valueType
****************************************************************************
*/
REPLAY_IMPORT
void MapGetValue(
    const ReplayMapConstSP& rm,
    const std::string& name,
    spi::Variant& value,
    ValueType& valueType);

REPLAY_IMPORT
std::tuple< spi::Variant, ValueType > MapGetValue(
    const ReplayMapConstSP& rm,
    const std::string& name);

SPI_REPLAY_END_NAMESPACE

#endif /* _SPI_REPLAY_REPLAY_HPP_*/

