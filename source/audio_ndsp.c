#include "audio_ndsp.h"
#include <3ds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool sReady = false;
static void *sBuf = NULL;
static size_t sBufCap = 0;
static ndspWaveBuf sWaveBuf;
static bool sWaveQueued = false;

static u16 read_u16_le(const u8 *p) {
    return (u16)(p[0] | (p[1] << 8));
}

static u32 read_u32_le(const u8 *p) {
    return (u32)(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24));
}

static void wait_channel_idle(void) {
    if (sWaveQueued && (sWaveBuf.status == NDSP_WBUF_QUEUED || sWaveBuf.status == NDSP_WBUF_PLAYING)) {
        ndspChnWaveBufClear(0);
        int guard = 0;
        while ((sWaveBuf.status == NDSP_WBUF_QUEUED || sWaveBuf.status == NDSP_WBUF_PLAYING) && guard++ < 50) {
            svcSleepThread(1000000LL);
        }
    }
}

static bool ensure_buf(size_t bytes) {
    if (bytes <= sBufCap && sBuf) return true;
    if (sBuf) linearFree(sBuf);
    sBuf = linearAlloc(bytes);
    sBufCap = sBuf ? bytes : 0;
    return sBuf != NULL;
}

bool Audio_Init(void) {
    if (sReady) return true;
    if (R_FAILED(ndspInit())) return false;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, 22050.0f);
    float mix[12] = {1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    ndspChnSetMix(0, mix);
    sReady = true;
    return true;
}

void Audio_Exit(void) {
    if (!sReady) return;
    ndspChnWaveBufClear(0);
    if (sBuf) {
        linearFree(sBuf);
        sBuf = NULL;
        sBufCap = 0;
    }
    ndspExit();
    sReady = false;
    sWaveQueued = false;
}

static bool play_synth_shape(float f0, float f1, int ms, float volume, int waveType) {
    if (!sReady) return false;
    const u32 sampleRate = 22050;
    u32 nsamples = (u32)((sampleRate * (u32)ms) / 1000U);
    if (nsamples == 0) return false;
    size_t bytes = nsamples * sizeof(s16);

    wait_channel_idle();
    if (!ensure_buf(bytes)) return false;

    s16 *pcm = (s16 *)sBuf;
    float phase = 0.0f;
    float v = (volume < 0.0f) ? 0.0f : (volume > 1.0f ? 1.0f : volume);

    for (u32 i = 0; i < nsamples; i++) {
        float t = (float)i / (float)nsamples;
        float freq = f0 + (f1 - f0) * t;
        phase += (2.0f * 3.14159265f * freq) / (float)sampleRate;
        float env = (1.0f - t) * (1.0f - t);
        float s = 0.0f;

        if (waveType == 0) {
            s = sinf(phase);
        } else if (waveType == 1) {
            float p = fmodf(phase / (2.0f * 3.14159265f), 1.0f);
            s = (p < 0.5f) ? (4.0f * p - 1.0f) : (3.0f - 4.0f * p);
        } else {
            u32 seed = (u32)(i * 1103515245u + 12345u);
            s = ((float)(seed & 0xFFFFu) / 32768.0f) - 1.0f;
        }
        pcm[i] = (s16)(s * env * v * 14000.0f);
    }

    DSP_FlushDataCache(sBuf, bytes);
    ndspChnSetRate(0, (float)sampleRate);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);

    float mix[12] = {v, v, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    ndspChnSetMix(0, mix);

    memset(&sWaveBuf, 0, sizeof(sWaveBuf));
    sWaveBuf.data_vaddr = sBuf;
    sWaveBuf.nsamples = nsamples;
    sWaveBuf.looping = false;
    sWaveBuf.status = NDSP_WBUF_FREE;

    ndspChnWaveBufAdd(0, &sWaveBuf);
    sWaveQueued = true;
    return true;
}

bool Audio_PlayCue(AudioCueId cue, float volume) {
    switch (cue) {
        case AUDIO_CUE_PAWN:       return play_synth_shape(300.0f, 240.0f, 50, volume, 0);
        case AUDIO_CUE_KNIGHT:     return play_synth_shape(520.0f, 780.0f, 75, volume, 1);
        case AUDIO_CUE_BISHOP:     return play_synth_shape(640.0f, 510.0f, 85, volume, 1);
        case AUDIO_CUE_ROOK:       return play_synth_shape(210.0f, 150.0f, 95, volume, 0);
        case AUDIO_CUE_QUEEN:      return play_synth_shape(880.0f, 1180.0f, 110, volume, 1);
        case AUDIO_CUE_KING:       return play_synth_shape(190.0f, 130.0f, 140, volume, 0);
        case AUDIO_CUE_CAPTURE:    return play_synth_shape(460.0f, 120.0f, 105, volume, 2);
        case AUDIO_CUE_CASTLE:     return play_synth_shape(390.0f, 585.0f, 125, volume, 1);
        case AUDIO_CUE_CHECK:      return play_synth_shape(740.0f, 1110.0f, 145, volume, 1);
        case AUDIO_CUE_MATE:       return play_synth_shape(987.0f, 493.0f, 240, volume, 1);
        case AUDIO_CUE_DRAW:       return play_synth_shape(440.0f, 440.0f, 150, volume * 0.8f, 0);
        case AUDIO_CUE_PREMOVE:    return play_synth_shape(600.0f, 600.0f, 40, volume * 0.7f, 1);
        case AUDIO_CUE_PUZZLE_OK:  return play_synth_shape(587.0f, 1174.0f, 140, volume, 1);
        case AUDIO_CUE_PUZZLE_BAD: return play_synth_shape(220.0f, 105.0f, 170, volume, 2);
        case AUDIO_CUE_BOOK_PAGE:  return play_synth_shape(720.0f, 960.0f, 70, volume * 0.85f, 1);
        case AUDIO_CUE_STYLE:      return play_synth_shape(780.0f, 620.0f, 55, volume * 0.75f, 1);
        default:                   return play_synth_shape(320.0f, 220.0f, 55, volume, 0);
    }
}

static bool play_wav_internal(const char *path, float volume, bool fallbackSynth) {
    if (!sReady || !path) return false;
    FILE *f = fopen(path, "rb");
    if (!f) {
        if (!fallbackSynth) return false;
        if (strstr(path, "capture"))    return Audio_PlayCue(AUDIO_CUE_CAPTURE, volume);
        if (strstr(path, "castle"))     return Audio_PlayCue(AUDIO_CUE_CASTLE, volume);
        if (strstr(path, "mate"))       return Audio_PlayCue(AUDIO_CUE_MATE, volume);
        if (strstr(path, "check"))      return Audio_PlayCue(AUDIO_CUE_CHECK, volume);
        if (strstr(path, "puzzle_ok"))  return Audio_PlayCue(AUDIO_CUE_PUZZLE_OK, volume);
        if (strstr(path, "puzzle_bad")) return Audio_PlayCue(AUDIO_CUE_PUZZLE_BAD, volume);
        if (strstr(path, "book"))       return Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, volume);
        if (strstr(path, "style"))      return Audio_PlayCue(AUDIO_CUE_STYLE, volume);
        return Audio_PlayCue(AUDIO_CUE_PAWN, volume);
    }

    u8 riffHdr[12];
    if (fread(riffHdr, 1, 12, f) != 12) { fclose(f); return false; }
    if (memcmp(riffHdr, "RIFF", 4) != 0 || memcmp(riffHdr + 8, "WAVE", 4) != 0) {
        fclose(f);
        return false;
    }

    u16 channels = 0, bits = 0, audioFmt = 0;
    u32 sampleRate = 22050;
    bool foundFmt = false, foundData = false;
    long dataOffset = 0;
    u32 dataSize = 0;

    while (!foundData) {
        u8 chHdr[8];
        if (fread(chHdr, 1, 8, f) != 8) break;
        u32 chunkSize = read_u32_le(chHdr + 4);
        long paddedSize = (long)(chunkSize + (chunkSize & 1U));

        if (memcmp(chHdr, "fmt ", 4) == 0 && chunkSize >= 16) {
            u8 fmt[16];
            if (fread(fmt, 1, 16, f) != 16) break;
            audioFmt = read_u16_le(fmt + 0);
            channels = read_u16_le(fmt + 2);
            sampleRate = read_u32_le(fmt + 4);
            bits = read_u16_le(fmt + 14);
            foundFmt = true;
            if (paddedSize > 16) fseek(f, paddedSize - 16, SEEK_CUR);
        } else if (memcmp(chHdr, "data", 4) == 0) {
            dataOffset = ftell(f);
            dataSize = chunkSize;
            foundData = true;
            break;
        } else {
            if (fseek(f, paddedSize, SEEK_CUR) != 0) break;
        }
    }

    if (!foundFmt || !foundData || audioFmt != 1 || bits != 16 ||
        (channels != 1 && channels != 2) || dataSize == 0) {
        fclose(f);
        return false;
    }

    if (dataSize > 512 * 1024) dataSize = 512 * 1024;
    if (fseek(f, dataOffset, SEEK_SET) != 0) { fclose(f); return false; }

    wait_channel_idle();
    if (!ensure_buf(dataSize)) { fclose(f); return false; }

    size_t got = fread(sBuf, 1, dataSize, f);
    fclose(f);
    if (got == 0) return false;

    DSP_FlushDataCache(sBuf, got);
    ndspChnSetRate(0, (float)sampleRate);
    ndspChnSetFormat(0, (channels == 2) ? NDSP_FORMAT_STEREO_PCM16 : NDSP_FORMAT_MONO_PCM16);

    float v = (volume < 0.0f) ? 0.0f : (volume > 1.0f ? 1.0f : volume);
    float mix[12] = {v, v, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    ndspChnSetMix(0, mix);

    memset(&sWaveBuf, 0, sizeof(sWaveBuf));
    sWaveBuf.data_vaddr = sBuf;
    sWaveBuf.nsamples = (u32)(got / (channels * 2));
    sWaveBuf.looping = false;
    sWaveBuf.status = NDSP_WBUF_FREE;

    ndspChnWaveBufAdd(0, &sWaveBuf);
    sWaveQueued = true;
    return true;
}

bool Audio_TryPlayWav(const char *path, float volume) {
    return play_wav_internal(path, volume, false);
}

bool Audio_PlayWav(const char *path, float volume) {
    return play_wav_internal(path, volume, true);
}
