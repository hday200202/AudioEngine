#include "Edits.hpp"
#include "AudioEngine.hpp"


void TrackHandle::setGain(float gain) {
    m_engine->submitEdit(SetTrackGain{m_id, gain});
}


void TrackHandle::setPan(float pan) {
    m_engine->submitEdit(SetTrackPan{m_id, pan});
}


void TrackHandle::setMute(bool mute) {
    m_engine->submitEdit(SetTrackMute{m_id, mute});
}


void TrackHandle::setSolo(bool solo) {
    m_engine->submitEdit(SetTrackSolo{m_id, solo});
}


float TrackHandle::getGain() const {
    return {};
}


float TrackHandle::getPan() const {
    return {};
}


bool TrackHandle::isMuted() const {
    return {};
}


bool TrackHandle::isSoloed() const {
    return {};
}


void ClipHandle::move(int64_t offset) {
    m_engine->submitEdit(MoveClip{m_id, offset});
}


void ClipHandle::moveToTrack(TrackID dst) {
    m_engine->submitEdit(MoveClipToTrack{m_id, dst});
}


void ClipHandle::resizeStart(int64_t amount) {
    m_engine->submitEdit(ResizeClipStart{m_id, amount});
}


void ClipHandle::resizeEnd(int64_t amount) {
    m_engine->submitEdit(ResizeClipEnd(m_id, amount));
}


void ClipHandle::setGain(float gain) {
    m_engine->submitEdit(SetClipGain{m_id, gain});
}


void ClipHandle::setPan(float pan) {
    m_engine->submitEdit(SetClipPan{m_id, pan});
}


uint64_t ClipHandle::getStart() const {
    return {};
}


uint64_t ClipHandle::getEnd() const {
    return {};
}


uint64_t ClipHandle::getOffset() const {
    return {};
}


float ClipHandle::getGain() const {
    return {};
}


float ClipHandle::getPan() const {
    return {};
}


TrackID ClipHandle::getTrack() const {
    return {};
}
