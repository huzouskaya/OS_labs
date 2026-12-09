#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define BITS 16
#define BPM 130.0
#define C4 261.63
#define D4 293.66
#define E4 329.63
#define F4 349.23
#define G4 392.00
#define A4 440.00
#define B3 246.94
#define CHANNELS 2
#define C5 (C4 * 2)
#define B4 (B3 * 2)
#define MELODY_LENGTH 16
#define SAMPLE_RATE 44100

typedef struct {
    double freq1;
    double freq2;
    int is_long;
} Note;

typedef struct {
    Note notes[3];
    int is_long;
} Measure;

Measure melody[] = {
    {{{F4, 0, 0}, {G4, 0, 0}, {G4, 0, 0}}, 0},
    {{{F4, 0, 0}, {G4, 0, 0}, {G4, 0, 0}}, 0},
    
    {{{E4, 0, 0}, {G4, 0, 0}, {G4, 0, 0}}, 0},
    {{{E4, 0, 0}, {G4, 0, 0}, {G4, 0, 0}}, 0},
    
    {{{D4, 0, 0}, {B4, 0, 0}, {B4, 0, 0}}, 0},
    {{{D4, 0, 0}, {B4, 0, 0}, {B4, 0, 0}}, 0},
    
    {{{C4, C5, 0}, {C4, C5, 0}, {C4, C5, 0}}, 0},
    {{{C4, C5, 0}, {B4, D4, 0}, {A4, E4, 0}}, 0},
    
    {{{F4, 0, 0}, {G4, 0, 0}, {G4, 0, 0}}, 0},
    {{{F4, 0, 0}, {G4, 0, 0}, {G4, 0, 0}}, 0},
    
    {{{E4, 0, 0}, {G4, 0, 0}, {G4, 0, 0}}, 0},
    {{{E4, 0, 0}, {G4, 0, 0}, {G4, 0, 0}}, 0},
    
    {{{D4, 0, 0}, {B4, 0, 0}, {B4, 0, 0}}, 0},
    {{{D4, 0, 0}, {B4, 0, 0}, {B4, 0, 0}}, 0},
    
    {{{C4, C5, 0}, {C4, C5, 0}, {C4, C5, 0}}, 0},
    {{{C4, C5, 0}, {0, 0, 0}, {0, 0, 0}}, 1},
};

double note_sample(double t, double freq, double duration, double amplitude) {
    double env;
    if (t < 0.01) {
        env = t / 0.01;
    } else if (t > duration - 0.05) {
        env = (duration - t) / 0.05;
    } else {
        env = 1.0;
    }
    return sin(2.0 * M_PI * freq * t) * amplitude * env;
}

int main() {
    const char* out = "data/waltz_dogs.wav";
    FILE* f = fopen(out, "wb");
    if (!f) { perror("fopen"); return 1; }

    double total_seconds = 25000.0;
    int64_t totalFrames = (int64_t)(total_seconds * SAMPLE_RATE);
    int64_t dataSize = totalFrames * CHANNELS * (BITS / 8);

    unsigned char hdr[44] = {0};
    memcpy(hdr, "RIFF", 4);
    
    uint32_t riffSize = 36 + (uint32_t)(dataSize & 0xFFFFFFFF);
    memcpy(hdr + 4, &riffSize, 4);
    
    memcpy(hdr + 8, "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    uint32_t fmtSize = 16; memcpy(hdr + 16, &fmtSize, 4);
    uint16_t fmt = 1; memcpy(hdr + 20, &fmt, 2);
    uint16_t nch = CHANNELS; memcpy(hdr + 22, &nch, 2);
    uint32_t rate = SAMPLE_RATE; memcpy(hdr + 24, &rate, 4);
    uint32_t br = SAMPLE_RATE * CHANNELS * BITS / 8; memcpy(hdr + 28, &br, 4);
    uint16_t ba = CHANNELS * BITS / 8; memcpy(hdr + 32, &ba, 2);
    uint16_t bps = BITS; memcpy(hdr + 34, &bps, 2);
    memcpy(hdr + 36, "data", 4);
    
    uint32_t dataSize32 = (uint32_t)(dataSize & 0xFFFFFFFF);
    memcpy(hdr + 40, &dataSize32, 4);
    
    fwrite(hdr, 1, 44, f);

    double beat_dur = 60.0 / BPM;
    double measure_dur = beat_dur * 3;

    short* buf = malloc(8192 * sizeof(short));
    int bi = 0;

    double current_time = 0.0;
    int melody_pos = 0;

    while (current_time < total_seconds) {
        Measure* m = &melody[melody_pos % MELODY_LENGTH];
        double t_measure = 0.0;
        double dur = m->is_long ? measure_dur * 2 : measure_dur;

        int beats_to_play = (m->notes[1].freq1 == 0 && m->notes[2].freq1 == 0) ? 1 : 3;
        double per_beat = dur / beats_to_play;

        for (int beat = 0; beat < beats_to_play; beat++) {
            Note* n = &m->notes[beat];
            double note_dur = per_beat;
            double amp = (beat == 0) ? 0.8 : 0.5;

            int64_t note_samples = (int64_t)(note_dur * SAMPLE_RATE);
            for (int64_t i = 0; i < note_samples; i++) {
                double t = i / (double)SAMPLE_RATE;
                double sample = 0.0;

                sample += note_sample(t, n->freq1, note_dur, amp);
                
                if (n->freq2 > 0) {
                    sample += note_sample(t, n->freq2, note_dur, amp * 0.7);
                }

                if (sample > 1.0) sample = 1.0;
                if (sample < -1.0) sample = -1.0;

                short s = (short)(sample * 32767);
                buf[bi++] = s;
                buf[bi++] = s;

                if (bi >= 8192) {
                    fwrite(buf, 2, bi, f);
                    bi = 0;
                }
            }

            t_measure += note_dur;
        }

        current_time += dur;
        melody_pos++;
    }

    if (bi) fwrite(buf, 2, bi, f);
    free(buf);
    fclose(f);

    printf("File is ready: %s (~%.2f MB)\n", out, (double)dataSize / 1048576.0);
    return 0;
}