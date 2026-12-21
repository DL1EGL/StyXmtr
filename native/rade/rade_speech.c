/*
  rade_speech - RADE V1 and V2 for StyXmtr: speech in, modem tone out, and
  back again.

  V1 and V2 are stable waveforms since rade_c v2.0.0: a change to the
  waveform or the weights comes as a new mode, not as an update. The mode is
  chosen per context with rs_tx_open_mode/rs_rx_open_mode; a context knows
  only one mode, and V1 and V2 do not understand each other.

  A thin wrapper around rade_c (https://github.com/freedv/rade_c, BSD-2) and
  the FARGAN/LPCNet parts of Opus. rade_c works on vocoder features: to send
  speech, the features have to be computed first, and after reception speech
  has to be made from them again. rade_tx_wav.c and rade_rx_wav.c in rade_c
  do exactly that for whole files; this does the same for a running stream,
  with an interface that can be called without structures (StyXmtr's
  dsp/rade.cpp, or Python via ctypes).

  Levels as in rade_c (RADE_INT16_SCALE): the modem tone goes out as the real
  part at half full scale (1.0 -> 16384 of 32768) and is fed back in on
  reception as a real signal with a factor of 4, as rade_tx_wav.c and
  rade_rx_wav.c do. The carriers sit at 1062-1875 Hz; the OFDM correlators
  discard the mirror image of the real signal, so no Hilbert transform is
  needed (comment in rade_rx_wav.c).
*/

#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "rade_api.h"
#include "rade_dsp.h"
#include "lpcnet.h"
#include "fargan.h"
#include "cpu_support.h"

#if defined(_WIN32)
#define RS_API __declspec(dllexport)
#else
#define RS_API __attribute__((visibility("default")))
#endif

/* Version of this interface; the loader checks it (kApiVersion in dsp/rade.cpp). */
#define RS_VERSION 4

/* Decoded speech not yet fetched: 1 s at 16 kHz. */
#define RS_RX_PCM_MAX 16000

/* Received V2 data symbols not yet fetched: 10 s of 40 ms frames. */
#define RS_RX_SYM_MAX 256

/* Longest transmitted text cycle in symbols (FreeDV: 4 blocks of 112). */
#define RS_TX_TEXT_MAX 4096

/* Frames for FARGAN to settle (fargan_cont), as in rade_rx_wav.c. */
#define RS_WARMUP_FRAMES 5

/* Modem tone as float (-1..1) to RADE complex values: factor 2/16384*32768 = 4. */
#define RS_RX_IN_SCALE (2.0f / RADE_INT16_SCALE * 32768.0f)

/* RADE real part as float (-1..1) for the sound card: 16384/32768 = 0.5. */
#define RS_TX_OUT_SCALE (RADE_INT16_SCALE / 32768.0f)

/* ---------------------------------------------------------------- Transmit */

typedef struct rs_tx {
    struct rade    *r;
    int             flags;          /* rade_open flags: V1 or V2 */
    LPCNetEncState *net;
    int             arch;
    int             n_features;     /* floats per modem frame */
    int             n_tx_out;       /* modem samples per modem frame */
    int             n_eoo_out;      /* modem samples of the end-of-over frame */
    int             frames_per_mf;  /* feature frames (10 ms) per modem frame */
    float          *features;
    RADE_COMP      *iq;
    int             feat_idx;
    opus_int16      pcm[LPCNET_FRAME_SIZE];
    int             pcm_fill;
    float           text[RS_TX_TEXT_MAX]; /* V2 data symbols, sent in a loop */
    int             text_n;
    int             text_at;
} rs_tx;

RS_API int rs_version(void) { return RS_VERSION; }
RS_API int rs_rade_version(void) { return rade_version(); }
RS_API int rs_modem_rate(void) { return RADE_FS; }
RS_API int rs_speech_rate(void) { return RADE_FS_SPEECH; }

RS_API void rs_tx_close(rs_tx *tx) {
    if (!tx) return;
    if (tx->r) rade_close(tx->r);
    if (tx->net) lpcnet_encoder_destroy(tx->net);
    free(tx->features);
    free(tx->iq);
    free(tx);
}

/* 1 = RADE V1, 2 = RADE V2. Nothing else exists. */
static int mode_flags(int version) {
    if (version == 1) return RADE_VERBOSE_0;
    if (version == 2) return RADE_VERBOSE_0 | RADE_MODE_V2;
    return -1;
}

RS_API rs_tx *rs_tx_open_mode(int version) {
    int flags = mode_flags(version);
    if (flags < 0) return NULL;
    rs_tx *tx = calloc(1, sizeof(rs_tx));
    if (!tx) return NULL;
    rade_initialize();
    tx->flags = flags;
    tx->arch = opus_select_arch();
    tx->net = lpcnet_encoder_create();
    tx->r = rade_open("", flags);
    if (!tx->net || !tx->r) {
        rs_tx_close(tx);
        return NULL;
    }
    tx->n_features = rade_n_features_in_out(tx->r);
    tx->n_tx_out = rade_n_tx_out(tx->r);
    tx->n_eoo_out = rade_n_tx_eoo_out(tx->r);
    tx->frames_per_mf = tx->n_features / RADE_NB_TOTAL_FEATURES;
    int n_iq = tx->n_eoo_out > tx->n_tx_out ? tx->n_eoo_out : tx->n_tx_out;
    tx->features = calloc((size_t)tx->n_features, sizeof(float));
    tx->iq = calloc((size_t)n_iq, sizeof(RADE_COMP));
    if (!tx->features || !tx->iq) {
        rs_tx_close(tx);
        return NULL;
    }
    return tx;
}

RS_API rs_tx *rs_tx_open(void) { return rs_tx_open_mode(1); }

/* Modem samples per frame: 960 in V1 (120 ms), fewer in V2. */
RS_API int rs_tx_frame_samples(const rs_tx *tx) { return tx->n_tx_out; }

/* New over: discard partial frames, restart the feature computation. */
RS_API void rs_tx_reset(rs_tx *tx) {
    if (!tx) return;
    tx->pcm_fill = 0;
    tx->feat_idx = 0;
    lpcnet_encoder_init(tx->net);
}

/* The most modem samples rs_tx_speech returns for n speech samples. */
RS_API int rs_tx_max_out(const rs_tx *tx, int n) {
    int frames = (tx->pcm_fill + n) / LPCNET_FRAME_SIZE + tx->feat_idx;
    return (frames / tx->frames_per_mf + 1) * tx->n_tx_out;
}

RS_API int rs_tx_eoo_samples(const rs_tx *tx) {
    return tx->n_tx_out + tx->n_eoo_out;
}

static int put_real(float *out, int at, int cap, const RADE_COMP *iq, int n) {
    for (int i = 0; i < n && at < cap; i++, at++) {
        out[at] = iq[i].real * RS_TX_OUT_SCALE;
    }
    return at;
}

/* V2 only: the data symbols (+1/-1) to send, one per modem frame, over and
   over (the callsign text of FreeDV's rade_text). n = 0 sends none. */
RS_API void rs_tx_set_text(rs_tx *tx, const float *syms, int n) {
    if (!tx) return;
    if (n < 0 || n > RS_TX_TEXT_MAX || !(tx->flags & RADE_MODE_V2)) n = 0;
    if (n > 0) memcpy(tx->text, syms, (size_t)n * sizeof(float));
    tx->text_n = n;
    tx->text_at = 0;
}

/* Output one modem frame once the features are complete. */
static int encode_frame(rs_tx *tx, float *out, int at, int cap) {
    if (tx->text_n > 0) {
        rade_tx_set_data_symbol(tx->r, tx->text[tx->text_at]);
        tx->text_at = (tx->text_at + 1) % tx->text_n;
    }
    int n = rade_tx(tx->r, tx->iq, tx->features);
    tx->feat_idx = 0;
    return put_real(out, at, cap, tx->iq, n);
}

/* Speech (16 kHz, int16) in; modem tone (8 kHz, float) out.
   Returns the number of samples written: 0 while a frame is filling. */
RS_API int rs_tx_speech(rs_tx *tx, const short *pcm, int n, float *out, int cap) {
    int at = 0;
    for (int i = 0; i < n; i++) {
        tx->pcm[tx->pcm_fill++] = pcm[i];
        if (tx->pcm_fill < LPCNET_FRAME_SIZE) continue;
        tx->pcm_fill = 0;
        lpcnet_compute_single_frame_features(
            tx->net, tx->pcm, &tx->features[tx->feat_idx * RADE_NB_TOTAL_FEATURES], tx->arch);
        if (++tx->feat_idx >= tx->frames_per_mf) {
            at = encode_frame(tx, out, at, cap);
        }
    }
    return at;
}

/* End of the over: fill the partial frame with silence and output it,
   then the end-of-over frame. */
RS_API int rs_tx_finish(rs_tx *tx, float *out, int cap) {
    int at = 0;
    if (tx->pcm_fill > 0) {
        memset(&tx->pcm[tx->pcm_fill], 0,
               (size_t)(LPCNET_FRAME_SIZE - tx->pcm_fill) * sizeof(opus_int16));
        tx->pcm_fill = 0;
        lpcnet_compute_single_frame_features(
            tx->net, tx->pcm, &tx->features[tx->feat_idx * RADE_NB_TOTAL_FEATURES], tx->arch);
        tx->feat_idx++;
    }
    if (tx->feat_idx > 0) {
        memset(&tx->features[tx->feat_idx * RADE_NB_TOTAL_FEATURES], 0,
               (size_t)(tx->frames_per_mf - tx->feat_idx) * RADE_NB_TOTAL_FEATURES * sizeof(float));
        at = encode_frame(tx, out, at, cap);
    }
    int n = rade_tx_eoo(tx->r, tx->iq);
    at = put_real(out, at, cap, tx->iq, n);
    rs_tx_reset(tx);
    return at;
}

/* ----------------------------------------------------------------- Receive */

typedef struct rs_rx {
    struct rade *r;
    int          flags;
    FARGANState  fargan;
    int          fargan_ready;
    float        cont[RS_WARMUP_FRAMES * RADE_NB_TOTAL_FEATURES];
    int          cont_frames;
    RADE_COMP   *in;
    int          in_fill;
    float       *feat;
    float       *eoo;
    float        pcm[RS_RX_PCM_MAX];
    int          pcm_fill;
    int          eoo_count;
    int          dropped;
    float        sym[RS_RX_SYM_MAX]; /* V2 data symbols; NAN marks a lost sync */
    int          sym_fill;
    int          was_sync;
} rs_rx;

RS_API void rs_rx_close(rs_rx *rx) {
    if (!rx) return;
    if (rx->r) rade_close(rx->r);
    free(rx->in);
    free(rx->feat);
    free(rx->eoo);
    free(rx);
}

RS_API rs_rx *rs_rx_open_mode(int version) {
    int flags = mode_flags(version);
    if (flags < 0) return NULL;
    rs_rx *rx = calloc(1, sizeof(rs_rx));
    if (!rx) return NULL;
    rade_initialize();
    rx->flags = flags;
    rx->r = rade_open("", flags);
    if (!rx->r) {
        rs_rx_close(rx);
        return NULL;
    }
    int n_eoo = rade_n_eoo_bits(rx->r);
    rx->in = calloc((size_t)rade_nin_max(rx->r), sizeof(RADE_COMP));
    rx->feat = calloc((size_t)rade_n_features_in_out(rx->r), sizeof(float));
    rx->eoo = calloc((size_t)(n_eoo > 0 ? n_eoo : 1), sizeof(float));
    if (!rx->in || !rx->feat || !rx->eoo) {
        rs_rx_close(rx);
        return NULL;
    }
    fargan_init(&rx->fargan);
    return rx;
}

RS_API rs_rx *rs_rx_open(void) { return rs_rx_open_mode(1); }

static void synth_restart(rs_rx *rx) {
    rx->fargan_ready = 0;
    rx->cont_frames = 0;
}

/* One feature frame to speech. The first five after sync tune FARGAN in
   and produce no sound (as in rade_rx_wav.c). */
static void synth_frame(rs_rx *rx, const float *feat) {
    if (!rx->fargan_ready) {
        memcpy(&rx->cont[rx->cont_frames * RADE_NB_TOTAL_FEATURES], feat,
               (size_t)RADE_NB_TOTAL_FEATURES * sizeof(float));
        if (++rx->cont_frames < RS_WARMUP_FRAMES) return;
        float packed[RS_WARMUP_FRAMES * NB_FEATURES];
        for (int i = 0; i < RS_WARMUP_FRAMES; i++) {
            memcpy(&packed[i * NB_FEATURES], &rx->cont[i * RADE_NB_TOTAL_FEATURES],
                   (size_t)NB_FEATURES * sizeof(float));
        }
        float zeros[FARGAN_CONT_SAMPLES];
        memset(zeros, 0, sizeof(zeros));
        fargan_init(&rx->fargan);
        fargan_cont(&rx->fargan, zeros, packed);
        rx->fargan_ready = 1;
        return;
    }
    if (rx->pcm_fill + LPCNET_FRAME_SIZE > RS_RX_PCM_MAX) {
        rx->dropped += LPCNET_FRAME_SIZE;
        return;
    }
    fargan_synthesize(&rx->fargan, &rx->pcm[rx->pcm_fill], feat);
    rx->pcm_fill += LPCNET_FRAME_SIZE;
}

static void demod_block(rs_rx *rx) {
    int has_eoo = 0;
    /* V2 has no end-of-over bits; rade_rx wants NULL there. */
    float *eoo = (rx->flags & RADE_MODE_V2) ? NULL : rx->eoo;
    int n_out = rade_rx(rx->r, rx->feat, &has_eoo, eoo, rx->in);
    rx->in_fill = 0;
    if (has_eoo) rx->eoo_count++;
    int sync = rade_sync(rx->r);
    if (rx->flags & RADE_MODE_V2) {
        /* One data symbol per decoded frame; a lost sync tells the text
           decoder that its place in the transmitter's cycle is gone. */
        float s = NAN;
        int put = 0;
        if (sync && n_out > 0) { s = rade_rx_get_data_symbol(rx->r); put = 1; }
        else if (!sync && rx->was_sync) put = 1;
        if (put) {
            if (rx->sym_fill == RS_RX_SYM_MAX) {
                memmove(rx->sym, &rx->sym[1], (RS_RX_SYM_MAX - 1) * sizeof(float));
                rx->sym_fill--;
            }
            rx->sym[rx->sym_fill++] = s;
        }
    }
    rx->was_sync = sync;
    if (!sync) {
        synth_restart(rx);
        return;
    }
    for (int i = 0; i + RADE_NB_TOTAL_FEATURES <= n_out; i += RADE_NB_TOTAL_FEATURES) {
        synth_frame(rx, &rx->feat[i]);
    }
}

/* Modem tone (8 kHz, float -1..1) in; speech (16 kHz, float) out.
   Returns the number of samples written. Without sync nothing comes out;
   the caller fills the gap. What does not fit into `cap` waits for the
   next call. */
RS_API int rs_rx_process(rs_rx *rx, const float *in, int n, float *out, int cap) {
    int i = 0;
    while (i < n) {
        int nin = rade_nin(rx->r);
        while (rx->in_fill < nin && i < n) {
            rx->in[rx->in_fill].real = in[i++] * RS_RX_IN_SCALE;
            rx->in[rx->in_fill].imag = 0.0f;
            rx->in_fill++;
        }
        if (rx->in_fill >= nin) demod_block(rx);
    }
    int give = rx->pcm_fill < cap ? rx->pcm_fill : cap;
    if (give > 0) {
        memcpy(out, rx->pcm, (size_t)give * sizeof(float));
        memmove(rx->pcm, &rx->pcm[give], (size_t)(rx->pcm_fill - give) * sizeof(float));
        rx->pcm_fill -= give;
    }
    return give;
}

/* State for the display. Frequency offset and SNR only apply with sync. */
RS_API int rs_rx_status(rs_rx *rx, float *freq_offset_hz, float *snr_db, int *eoo_count) {
    int sync = rade_sync(rx->r);
    if (freq_offset_hz) *freq_offset_hz = sync ? rade_freq_offset(rx->r) : 0.0f;
    if (snr_db) *snr_db = sync ? rade_snrdB_3k_est(rx->r) : 0.0f;
    if (eoo_count) *eoo_count = rx->eoo_count;
    return sync;
}

/* V2 only, 0 for V1: +1 if the signal sits too high in audio frequency, -1 if
   too low, 0 otherwise. V2 corrects offsets within +/-31.25 Hz; between that
   and about +/-94 Hz it detects the offset, refuses to sync and says which
   way to tune. Held for about 2 s after the last failed attempt. */
RS_API int rs_rx_mistune(rs_rx *rx) { return rade_mistune(rx->r); }

/* V2 only, 0 for V1: sample clock offset of the receiver against the
   transmitter in ppm, settles about 30 s after sync. */
RS_API float rs_rx_clock_ppm(rs_rx *rx) { return rade_clock_offset_ppm(rx->r); }

/* V2 only: the data symbols received since the last call (soft, +/-), NAN
   where sync was lost. Returns how many were written. */
RS_API int rs_rx_take_symbols(rs_rx *rx, float *out, int cap) {
    int give = rx->sym_fill < cap ? rx->sym_fill : cap;
    if (give > 0) {
        memcpy(out, rx->sym, (size_t)give * sizeof(float));
        memmove(rx->sym, &rx->sym[give], (size_t)(rx->sym_fill - give) * sizeof(float));
        rx->sym_fill -= give;
    }
    return give;
}

/* Forget everything: a new receiver in the same memory. */
RS_API void rs_rx_reset(rs_rx *rx) {
    if (!rx) return;
    struct rade *fresh = rade_open("", rx->flags);
    if (fresh) {
        /* Only swap once the new context exists; otherwise keep the old one. */
        rade_close(rx->r);
        rx->r = fresh;
    }
    rx->in_fill = 0;
    rx->pcm_fill = 0;
    rx->sym_fill = 0;
    rx->was_sync = 0;
    synth_restart(rx);
}
