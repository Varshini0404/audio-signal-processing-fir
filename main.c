/*
 main.c
 Real-time audio capture -> FIR filtering -> playback
 Block FFT using KissFFT -> write spectrum to spectrum.csv

 Build notes (CodeBlocks/MinGW64 + MSYS2 PortAudio):
  - Add kiss_fft.c to Sources, kiss_fft.h to Headers
  - Add compiler search dir: C:\msys64\mingw64\include
  - Add linker search dir: C:\msys64\mingw64\lib
  - Link library: libportaudio.dll.a
  - Copy libportaudio.dll into bin\Debug\ (or where exe is)
  - Place coeffs.txt in project root (same folder as .cbp / main.c)
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <portaudio.h>
#include "kiss_fft.h"

#define SAMPLE_RATE     44100
#define FRAMES_PER_BUFFER 512
#define FFT_SIZE        FRAMES_PER_BUFFER
#define MAX_TAPS        2048

typedef float SAMPLE;

/* FIR structures */
static float *h = NULL;
static int numTaps = 0;
static float *delayLine = NULL;
static int delayIndex = 0;

/* KissFFT cfg pointer */
static kiss_fft_cfg fft_cfg = NULL;

/* Load coefficients (coeffs.txt format: first line N, then N floats) */
int load_coeffs(const char *fname) {
    FILE *f = fopen(fname, "r");
    if (!f) { fprintf(stderr, "Cannot open coeffs file: %s\n", fname); return -1; }
    if (fscanf(f, "%d", &numTaps) != 1) { fclose(f); return -1; }
    if (numTaps <= 0 || numTaps > MAX_TAPS) { fclose(f); return -1; }
    h = (float*)malloc(sizeof(float)*numTaps);
    if (!h) { fclose(f); return -1; }
    for (int i = 0; i < numTaps; ++i) {
        double tmp;
        if (fscanf(f, "%lf", &tmp) != 1) { fclose(f); free(h); return -1; }
        h[i] = (float)tmp;
    }
    fclose(f);
    delayLine = (float*)calloc(numTaps, sizeof(float));
    if (!delayLine) { free(h); return -1; }
    delayIndex = 0;
    return 0;
}

/* Simple circular-buffer FIR sample processor */
static inline float fir_process_sample(float x) {
    delayLine[delayIndex] = x;
    float y = 0.0f;
    int idx = delayIndex;
    for (int k = 0; k < numTaps; ++k) {
        y += h[k] * delayLine[idx];
        idx--;
        if (idx < 0) idx = numTaps - 1;
    }
    delayIndex++;
    if (delayIndex >= numTaps) delayIndex = 0;
    return y;
}

/* PortAudio callback */
static int paCallback(const void *inputBuffer, void *outputBuffer,
                      unsigned long framesPerBuffer,
                      const PaStreamCallbackTimeInfo* timeInfo,
                      PaStreamCallbackFlags statusFlags,
                      void *userData) {
    const SAMPLE *in = (const SAMPLE*)inputBuffer;
    SAMPLE *out = (SAMPLE*)outputBuffer;
    static kiss_fft_cpx in_fft[FFT_SIZE];
    static kiss_fft_cpx out_fft[FFT_SIZE];

    (void) timeInfo;
    (void) statusFlags;
    (void) userData;

    if (!inputBuffer) {
        /* silence */
        for (unsigned int i = 0; i < framesPerBuffer; ++i) out[i] = 0.0f;
        return paContinue;
    }

    /* Apply FIR per sample and fill FFT input */
    for (unsigned int i = 0; i < framesPerBuffer; ++i) {
        float xin = in[i];
        float y = fir_process_sample(xin);
        out[i] = y; /* playback filtered audio */
        in_fft[i].r = y;
        in_fft[i].i = 0.0f;
    }

    /* Run FFT (forward) */
    kiss_fft(fft_cfg, in_fft, out_fft);

    /* Write magnitude spectrum to spectrum.csv (overwrite each block) */
    FILE *fspec = fopen("spectrum.csv", "w");
    if (fspec) {
        for (int k = 0; k < FFT_SIZE/2; ++k) {
            float mag = sqrtf(out_fft[k].r*out_fft[k].r + out_fft[k].i*out_fft[k].i);
            if (k) fprintf(fspec, ",");
            fprintf(fspec, "%0.6f", mag);
        }
        fprintf(fspec, "\n");
        fclose(fspec);
    }

    return paContinue;
}

int main(int argc, char *argv[]) {
    (void) argc; (void) argv;

    const char *coeff_file = "coeffs.txt"; /* must be in same folder (project root) */
    if (load_coeffs(coeff_file) != 0) {
        fprintf(stderr, "Error loading coefficients. Ensure coeffs.txt exists in project folder.\n");
        return 1;
    }

    /* init Kiss FFT */
    fft_cfg = kiss_fft_alloc(FFT_SIZE, 0, NULL, NULL);
    if (!fft_cfg) { fprintf(stderr, "KissFFT alloc failed\n"); return 1; }

    PaError err = Pa_Initialize();
    if (err != paNoError) { fprintf(stderr, "PortAudio init error: %s\n", Pa_GetErrorText(err)); return 1; }

    PaStream *stream;
    PaStreamParameters inputParameters, outputParameters;

    inputParameters.device = Pa_GetDefaultInputDevice();
    if (inputParameters.device == paNoDevice) { fprintf(stderr, "No default input device.\n"); goto cleanup_pa; }
    inputParameters.channelCount = 1;
    inputParameters.sampleFormat = paFloat32;
    inputParameters.suggestedLatency = Pa_GetDeviceInfo(inputParameters.device)->defaultLowInputLatency;
    inputParameters.hostApiSpecificStreamInfo = NULL;

    outputParameters.device = Pa_GetDefaultOutputDevice();
    if (outputParameters.device == paNoDevice) { fprintf(stderr, "No default output device.\n"); goto cleanup_pa; }
    outputParameters.channelCount = 1;
    outputParameters.sampleFormat = paFloat32;
    outputParameters.suggestedLatency = Pa_GetDeviceInfo(outputParameters.device)->defaultLowOutputLatency;
    outputParameters.hostApiSpecificStreamInfo = NULL;

    err = Pa_OpenStream(&stream,
                        &inputParameters,
                        &outputParameters,
                        SAMPLE_RATE,
                        FRAMES_PER_BUFFER,
                        paNoFlag,
                        paCallback,
                        NULL);
    if (err != paNoError) { fprintf(stderr, "Pa_OpenStream error: %s\n", Pa_GetErrorText(err)); goto cleanup_pa; }

    err = Pa_StartStream(stream);
    if (err != paNoError) { fprintf(stderr, "Pa_StartStream error: %s\n", Pa_GetErrorText(err)); goto cleanup_stream; }

    printf("Running... speak into the mic. Press Enter to stop.\n");
    getchar();

    Pa_StopStream(stream);
    Pa_CloseStream(stream);

cleanup_stream:
    Pa_Terminate();
cleanup_pa:
    if (fft_cfg) free(fft_cfg);
    if (h) free(h);
    if (delayLine) free(delayLine);
    return 0;
}
