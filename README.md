# llvm-bounds-elision

An LLVM pass that folds unsigned array bounds branches when a loop's last possible index is below a dominating lower bound on its length.

~~~sh
docker compose run --build --rm check
~~~

The pass looks for simple affine positive-stride loops with a constant upper bound on the number of backedges. It computes the last possible index in a wider integer type. The length has to be a by-value argument and the guard must dominate the check on the right branch edge.

One test uses indices 1, 3, …, 8191. A guard that requires length 8192 proves the check is redundant. Lower the guard to 8191 and the same loop must still trap on its last iteration.
