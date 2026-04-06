clear; clc;

// Project folder
cd("C:/Users/yashw/Documents/DSP_Project/pro1/");

// Read filter type from coeffs.txt title tag (optional fallback)
filter_title = "Real-Time Spectrum";
if fileinfo("filter_type.txt") <> [] then
    filter_title = mgetl("filter_type.txt");
end

// Create figure window
fig_num = scf();
clf(fig_num);

while %t
    
    if fileinfo("spectrum.csv") <> [] then
        
        M = csvRead("spectrum.csv", ",");
        
        if size(M, "c") > 20 then
            mags = M(1, :);
            N = length(mags);
            freqs = linspace(0, 44100/2, N);

            scf(fig_num);
            clf();

            plot(freqs, 20*log10(mags + 1e-12));
            xlabel("Frequency (Hz)");
            ylabel("Magnitude (dB)");
            title(filter_title + " Filter");
            xgrid();
        end
    end
    
    sleep(100);
end
