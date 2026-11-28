# llvm-bounds-elision

An LLVM pass that removes an array bounds branch when a loop's largest index is below a dominating lower bound on its length.

LLVM 18's default `-O2` leaves the check in a scan whose entry guard selects one of two minimum lengths. Running the pass before the same optimization pipeline reduced the scan from **188 to 140 bytes** and its median call time from **3.29 to 2.29 µs**. Both builds still trapped on all **81** invalid cases in the counterexample workload.

![Safe scan timing and size, alongside trap counts for the counterexample](results/bounds.png)

~~~sh
docker compose run --build --rm check
~~~

This builds the plugin, runs `lit` and `FileCheck`, and compares both optimized binaries against a reference C sum. Each function gets 400 seeded inputs around the guard boundaries. The driver checks that the counterexample child processes terminate with `SIGILL` and that safe inputs return the expected value. The benchmark alternates seven runs of each build, with 120,000 calls per run on an i7-14700F in a Linux container. [Raw timings](results/run.json).

## The proof

ScalarEvolution supplies an affine index and a constant upper bound on the number of backedges. The pass computes the maximum index in a wider integer type before it considers folding the check. It also requires an unsigned lower bound on the length, which is a by-value function argument. The edge making that bound true must dominate the check. When the guard selects between two literal lengths, the proof uses the smaller one.

The safe scan visits odd indices through 8191. Its two entry thresholds are 8192 and 16384, so either threshold proves the maximum index fits. The counterexample lets length 8191 through. The final index is also 8191 and must trap. The IR tests also retain checks when the length comes from a volatile load or an induction can wrap.

The pass uses the LLVM New Pass Manager, DominatorTree and ScalarEvolution. [LLVM pass guide](https://llvm.org/docs/WritingAnLLVMNewPMPass.html).
