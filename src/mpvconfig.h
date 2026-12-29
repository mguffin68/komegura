#pragma once
#include <QString>
#include <mpv/client.h>

// Where the person's own picture and sound options come from.
namespace MpvConfig {

struct Source
{
    QString path; // empty when there is no file
    bool shared = false; // written for mpv itself rather than for Komegura
};

// Komegura's own mpv.conf when there is one, otherwise the regular one.
Source find();

// Sets Komegura's defaults, then the person's options, then again whatever the
// built-in player can't do without. Call before mpv_initialize, so that nothing
// in the file can open a window or a log on its way in.
void apply(mpv_handle *mpv, const Source &source);

}
