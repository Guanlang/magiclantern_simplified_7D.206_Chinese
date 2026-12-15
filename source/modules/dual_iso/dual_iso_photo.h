/* Dual ISO still-photo settings. GPL v2 or later. */
#ifndef ML_DUAL_ISO_PHOTO_H
#define ML_DUAL_ISO_PHOTO_H

/* Canon quality packs the optional JPEG and the RAW size separately. */
static inline int dual_iso_full_raw(int quality, int raw_quality)
{
    return (quality & 0xFE00FF) == (raw_quality & 0xFE00FF);
}

/* DIGIC IV uses bit 16 for JPEG, independently of size and compression. */
static inline int dual_iso_has_jpeg(int quality)
{
    return (quality & 0x10000) != 0;
}

/* Absolute settings are zero-based full stops from ISO 100.
 * Relative settings -12..-7 and -6..-1 encode -6..-1 and +1..+6 EV.
 * Canon uses 72 for ISO 100 and eight units per stop. */
static inline int dual_iso_requested_index(int setting, int primary)
{
    if (setting >= 0) return setting;
    if (!primary) return 0; /* caller must check Auto ISO before applying */
    int delta = setting < -6 ? setting + 6 : setting + 7;
    return (primary - 72) / 8 + delta;
}

enum dual_iso_photo_plan
{
    PHOTO_DISABLED,
    PHOTO_NEEDS_RAW,
    PHOTO_JPEG_PROTECTED,
    PHOTO_NEEDS_ISO,
    PHOTO_NORMAL,
    PHOTO_DUAL
};

/* The 7D uses the current file counter for alternating single shots.
 * A relative offset has no reference until a manual ISO is available. */
static inline enum dual_iso_photo_plan dual_iso_plan_7d(
    int enabled, int full_raw, int protect_jpeg, int primary,
    int recovery, int alternate, int file_number)
{
    if (!enabled) return PHOTO_DISABLED;
    if (!full_raw) return PHOTO_NEEDS_RAW;
    if (protect_jpeg) return PHOTO_JPEG_PROTECTED;
    if (!primary && recovery < 0) return PHOTO_NEEDS_ISO;
    if (alternate && !(file_number & 1)) return PHOTO_NORMAL;
    return PHOTO_DUAL;
}

/* Both the menu and LiveView must wait for the previous gain table to
 * be restored before indicating that an ordinary JPEG can be taken. */
enum dual_iso_photo_state
{
    DISO_OFF, DISO_PENDING, DISO_FAILED, DISO_RAW, DISO_JPEG,
    DISO_MANUAL, DISO_NORMAL, DISO_AUTO, DISO_SAME, DISO_ACTIVE
};

static inline enum dual_iso_photo_state dual_iso_state_7d(
    enum dual_iso_photo_plan plan, int failed, int updating,
    int applied, int requested, int primary)
{
    if (failed) return DISO_FAILED;
    if (updating) return DISO_PENDING;
    if (plan != PHOTO_DUAL && applied >= 0) return DISO_PENDING;
    switch (plan)
    {
        case PHOTO_DISABLED:       return DISO_OFF;
        case PHOTO_NEEDS_RAW:      return DISO_RAW;
        case PHOTO_JPEG_PROTECTED: return DISO_JPEG;
        case PHOTO_NEEDS_ISO:      return DISO_MANUAL;
        case PHOTO_NORMAL:         return DISO_NORMAL;
        case PHOTO_DUAL:           break;
    }
    if (applied < 0 || applied != requested) return DISO_PENDING;
    if (!primary) return DISO_AUTO;
    return primary == 72 + applied * 8 ? DISO_SAME : DISO_ACTIVE;
}

#endif
