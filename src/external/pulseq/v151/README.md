# Updating the Pulseq reader

The v151 folder name is retained for existing build and include paths.
ExternalSequence.cpp and ExternalSequence.h are based on Pulseq commit
03f018de73da2dd8462ce4bfd5ae9f823bcd99d1 (MATLAB 1.5.2).
The MD5 implementation is maintained separately in SeqEyes.

For the next update, use the two files at the recorded commit as the common
ancestor in a three-way merge. Review the following local behavior.

- Both the version probe and file loader recognize binary content by its magic bytes.
  Binary signature fields are read without verifying the digest.
- Keep PMC and custom counters including TRID. Custom IDs are sequence-local
  and must stay outside the fixed-size label bookkeeping arrays.
- Preserve raw RF shapes for Roos pTx detection and all oversampled gradient
  samples for PNS. Accept gradient rasters other than 10 microseconds.
- Retain block-specific decode errors, checks for incomplete binary records,
  and the C++17 phase scaling lambda.

Run PulseqOpenControllerFakeUiTest and RfMultichannelDetectionTest after merging.
The binary fixtures can be regenerated in MATLAB with Pulseq 1.5.2 from the
repository root.

~~~matlab
s = mr.Sequence();
s.addBlock(mr.makeBlockPulse(pi/2,'Duration',1e-3,'use','excitation'), ...
    mr.makeLabel('SET','TRID',7));
s.addBlock(mr.makeTrapezoid('x','FlatTime',1e-3,'FlatArea',10,'RiseTime',100e-6), ...
    mr.makeAdc(16,'Duration',1e-3,'Delay',100e-6));
s.writeBinary('test/seq_files/rf_trid_adc.bseq');

source = mr.Sequence();
source.read('test/seq_files/gre2d_pTxSingleChan_8Tx.seq');
s = mr.Sequence(mr.opts('rfRasterTime',source.rfRasterTime));
s.addBlock(source.getBlock(1).rf);
s.writeBinary('test/seq_files/roos_8tx.bseq');
~~~
