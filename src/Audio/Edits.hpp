# pragma once

#include <variant>

#include "Clip.hpp"
#include "Track.hpp"

class AudioEngine;

struct SetTrackGain {
    TrackID track;
    float gain;
};

struct SetTrackPan {
    TrackID track;
    float pan;
};

struct SetTrackMute {
    TrackID track;
    bool mute;
};

struct SetTrackSolo {
    TrackID track;
    bool solo;
};

struct SetTrackName {
    TrackID track;
    std::string name;
};

struct MoveClip {
    ClipID clip;
    int64_t offset;
};

struct MoveClipToTrack {
    ClipID clip;
    TrackID destination;
};

struct ResizeClipStart {
    ClipID clip;
    int64_t amount;
};

struct ResizeClipEnd {
    ClipID clip;
    int64_t amount;
};

struct SetClipGain {
    ClipID clip;
    float gain;
};

struct SetClipPan {
    ClipID clip;
    float pan;
};

using Edit = std::variant<
    SetTrackGain,   SetTrackPan,        SetTrackMute,
    SetTrackSolo,   SetTrackName,
    
    MoveClip,       MoveClipToTrack,    ResizeClipStart,
    ResizeClipEnd,  SetClipGain,        SetClipPan
>;


class TrackHandle {
public:
    void setGain(float gain);
    void setPan(float pan);
    void setMute(bool mute);
    void setSolo(bool solo);

    float getGain() const;
    float getPan() const;
    bool isMuted() const;
    bool isSoloed() const;

    TrackID getID() const { return m_id; }

private:
    AudioEngine* m_engine = nullptr;
    TrackID m_id;

    TrackHandle(AudioEngine& engine, TrackID id)
    : m_engine(&engine), m_id(id) {}

    friend class AudioEngine;
};


class ClipHandle {
public:
    void move(int64_t offset);
    void moveToTrack(TrackID dst);
    void resizeStart(int64_t amount);
    void resizeEnd(int64_t amount);
    void setGain(float gain);
    void setPan(float pan);

    ClipID getID() const { return m_id; }

    uint64_t getStart() const;
    uint64_t getEnd() const;
    uint64_t getOffset() const;
    float getGain() const;
    float getPan() const;
    TrackID getTrack() const;

private:
    AudioEngine* m_engine = nullptr;
    ClipID m_id;

    ClipHandle(AudioEngine& engine, ClipID id)
    : m_engine(&engine), m_id(id) {}

    friend class AudioEngine;
};