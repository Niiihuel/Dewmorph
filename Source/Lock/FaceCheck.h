//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <sys/types.h>
#include <thread>

namespace dewmorph {

enum class FaceAnswer { Known, Unknown, Unseen };

// Of what looks for the face of who has locked the screen, and of what grants the rights of an administrator.
constexpr const char *faceService = "dewmorph-face";
constexpr const char *administratorService = "polkit-1";

// Whether the rules of this service ask Biopass, and it knows a face of who runs this.
bool canCheckFace(const char *service);

// Asks PAM, which has the camera look for seconds. `folder` has the rules in place of the system's.
FaceAnswer checkFace(const char *folder = nullptr);

// The same in a process of its own, `dewmorph face`, so that the camera goes off at once when this is gone.
class FaceCheck final {
    public:
    // `answered` is called on the main thread, and not once this is gone.
    explicit FaceCheck(std::function<void(FaceAnswer)> answered);

    ~FaceCheck();

    FaceCheck(const FaceCheck &) = delete;

    FaceCheck &operator=(const FaceCheck &) = delete;

    private:
    const std::shared_ptr<std::function<void(FaceAnswer)>> answered_;
    std::mutex lock_;
    // Zero once it ended.
    pid_t process_ = 0;
    std::thread thread_;
};

} // namespace dewmorph
