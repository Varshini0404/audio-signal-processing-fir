clear;
clc;

// ==============================
// USER SETTINGS
// ==============================

// Sampling frequency
Fs = 44100;

// Filter length (odd number recommended)
N = 101;
M = N - 1;

// Select filter: "low" or "high"
filter_type = "low";

// Cutoff frequency (Hz)
fc = 3000;
Wc = fc / (Fs/2); // Normalize cutoff

// ==============================
// TIME INDEX
// ==============================
n = 0:M;
m = n - M/2;

// ==============================
// IDEAL IMPULSE RESPONSE
// ==============================
select filter_type
case "low" then
    hd = 2 * Wc * sinc(2 * Wc * m);

case "high" then
    hd = sinc(m) - 2 * Wc * sinc(2 * Wc * m);

otherwise
    error("Invalid filter type! Use low or high");
end

// ==============================
// HAMMING WINDOW
// ==============================
w = 0.54 - 0.46 * cos(2 * %pi * n / M);
h = hd .* w;

// ==============================
// SAVE FILTER TYPE for Live Plot
// ==============================
ft = mopen("filter_type.txt", "w");
mputl(filter_type, ft);
mclose(ft);

// ==============================
// SAVE COEFFICIENTS
// ==============================
fd = mopen("coeffs.txt", "w");
mfprintf(fd, "%d\n", N);
for i = 1:N
    mfprintf(fd, "%1.12f\n", h(i));
end
mclose(fd);

// ==============================
// FREQUENCY RESPONSE (zero-padding FFT)
// ==============================
FFT_LEN = 4096;
H = fft([h zeros(1, FFT_LEN - N)]);
mag = abs(H(1:FFT_LEN/2));
mag_db = 20 * log10(mag + 1e-12);
freqs = (0:(FFT_LEN/2 - 1)) * (Fs / FFT_LEN);

// ==============================
// DISPLAY RESPONSE
// ==============================
clf();
plot(freqs, mag_db);
xlabel("Frequency (Hz)");
ylabel("Magnitude (dB)");
title("FIR " + filter_type + " Pass Filter Response");
xgrid();
