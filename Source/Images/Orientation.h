//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace dewmorph {

// How the pixels of a JPEG are to be seen, from 1 to 8 as Exif has it: 1 is as they are.
int orientationOf(std::string_view picture);

// The same JPEG, which is seen another way: its pixels are not touched. None if it is not one.
std::optional<std::string> withOrientation(const std::string &picture, int orientation);

// A quarter of a turn from the one that it has.
int turnedOrientation(int orientation, bool isLeft);

// The same PNG with its pixels in other places, and all else that it has. None if it is not one.
std::optional<std::string> turnedPng(const std::string &picture, bool isLeft);

} // namespace dewmorph
