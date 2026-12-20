# Text and binary viewer tests

Each pair comes from one sequence object created with [Pulseq at 03f018d](https://github.com/pulseq/pulseq/tree/03f018de73da2dd8462ce4bfd5ae9f823bcd99d1).
To regenerate from the SeqEyes repository root in MATLAB, use that checkout:

```matlab
addpath('test/tools')
generate_binary_equivalence('/path/to/pulseq')
```

CI opens the checked-in pairs with SeqEyes. It requires no MATLAB installation.
