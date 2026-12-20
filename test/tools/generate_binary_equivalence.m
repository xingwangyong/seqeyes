function generate_binary_equivalence(pulseqDir, outputDir)
% Generate small paired fixtures without running or modifying upstream demos.
if nargin < 2
    outputDir = fullfile(fileparts(mfilename('fullpath')), '..', 'seq_files', 'binary_equivalence');
end
toolbox = fullfile(pulseqDir, 'matlab');
assert(isfile(fullfile(toolbox, '+mr', '@Sequence', 'writeBinary.m')));
oldPath = path;
cleanup = onCleanup(@() path(oldPath));
addpath(toolbox);
assert(startsWith(which('mr.Sequence'), [toolbox filesep]), 'Unexpected Pulseq toolbox on path');
if ~isfolder(outputDir)
    mkdir(outputDir);
end

rf = mr.makeBlockPulse(pi/2, 'Duration', 1e-3, 'use', 'excitation');
gx = mr.makeTrapezoid('x', 'Amplitude', 10000, 'FlatTime', 640e-6, 'RiseTime', 100e-6);
adc = mr.makeAdc(32, 'Dwell', 20e-6, 'Delay', gx.riseTime);
blip = mr.makeTrapezoid('y', 'Amplitude', 5000, 'FlatTime', 40e-6, 'RiseTime', 50e-6);

seq = mr.Sequence();
seq.addBlock(rf);
seq.addBlock(adc);
writePair(seq, outputDir, 'fid');

seq = mr.Sequence();
seq.addBlock(mr.makeSincPulse(pi/4, 'Duration', 1e-3, 'use', 'excitation'));
seq.addBlock(mr.scaleGrad(gx, -0.5));
seq.addBlock(gx, adc);
writePair(seq, outputDir, 'gre');

seq = mr.Sequence();
seq.addBlock(rf, mr.makeLabel('SET','LIN',0), mr.makeLabel('SET','TRID',7));
for k = 1:4
    if k > 1
        seq.addBlock(blip, mr.makeLabel('INC','LIN',1));
    end
    seq.addBlock(mr.scaleGrad(gx, (-1)^(k-1)), adc, mr.makeLabel('SET','REV',mod(k-1,2)));
end
writePair(seq, outputDir, 'epi_labels');

seq = mr.Sequence();
seq.addBlock(rf);
seq.addBlock(1e-3, mr.makeSoftDelay(0, 'TE', 'offset', -2e-3));
seq.addBlock(gx, adc);
writePair(seq, outputDir, 'soft_delay');

seq = mr.Sequence();
seq.addBlock(rf, mr.makeRfShim([1, 0.5i, -0.25, -0.75i]));
seq.addBlock(adc);
writePair(seq, outputDir, 'rf_shim');

seq = mr.Sequence();
seq.addBlock(rf);
for angle = [0, pi/2, pi/4]
    seq.addBlock(gx, adc, mr.makeRotation(angle));
end
writePair(seq, outputDir, 'radial_rotation');

seq = mr.Sequence();
seq.addBlock(rf);
t = linspace(0, 1, 100);
g = 2000 * sin(pi*t) .* exp(4i*pi*t);
seq.addBlock(mr.makeArbitraryGrad('x', real(g), 'first', 0, 'last', 0), ...
    mr.makeArbitraryGrad('y', imag(g), 'first', 0, 'last', 0), adc);
writePair(seq, outputDir, 'spiral');

seq = mr.Sequence();
seq.addBlock(rf);
seq.addBlock(mr.makeExtendedTrapezoid('z', 'Times', [0 100 350 840]*1e-6, ...
    'Amplitudes', [0 5000 -2000 0]), adc);
writePair(seq, outputDir, 'extended_trap');

seq = mr.Sequence();
seq.addBlock(rf);
seq.addBlock(mr.makeArbitraryGrad('x', [0 1000 2000 1500 1000 500 0], ...
    'oversampling', true, 'first', 0, 'last', 0));
seq.addBlock(adc);
writePair(seq, outputDir, 'oversampled');

sys = mr.opts('gradRasterTime', 20e-6, 'blockDurationRaster', 20e-6);
seq = mr.Sequence(sys);
seq.addBlock(rf);
seq.addBlock(mr.makeArbitraryGrad('y', [0 1000 500 0], 'system', sys, 'first', 0, 'last', 0));
seq.addBlock(adc);
writePair(seq, outputDir, 'raster_20us');
end

function writePair(seq, folder, name)
seq.setDefinition('Name', name);
[ok, errors] = seq.checkTiming();
assert(ok, '%s: %s', name, strjoin(errors, newline));
seq.write(fullfile(folder, [name '.seq']));
seq.writeBinary(fullfile(folder, [name '.bseq']));
end
