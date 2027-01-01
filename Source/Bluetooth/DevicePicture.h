//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Bluetooth/BluetoothService.h"
#include "Morphglass/Images/Image.h"
#include <filesystem>

namespace dewmorph {

// The name of the drawing that is most like it, such as `airpods-pro`. Empty when there is none.
std::string deviceKind(const BluetoothDevice &device);

// The user's own picture of that very model or of its kind, in `devices` of the folder of data of the shell,
// or the drawing that comes with it. Null when there is none.
std::shared_ptr<const morphglass::Image> devicePicture(const BluetoothDevice &device);

// The same from the first of these folders that has it.
std::filesystem::path
devicePictureFile(const BluetoothDevice &device, const std::vector<std::filesystem::path> &folders);

} // namespace dewmorph
