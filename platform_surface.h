#pragma once
// Platform-neutral input to the presentation layer. The renderer supplies
// a premultiplied BGRA bitmap; the backend controls only placement/visibility.
namespace platform {
struct Frame {int x,y,w,h;bool pixelsChanged;};
}
