#pragma once

struct Camera;

class CameraController
{
public:
    virtual ~CameraController() = default;
    virtual void update(Camera&, float elapsedSeconds, float aspectRatio) const = 0;
};
