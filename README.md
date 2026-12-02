# WLP4 → ARM64 compiler

A compiler for **WLP4**, a small subset of C++, that turns WLP4 source code into ARM64 assembly. It's written in plain C++ using only the standard library, and was built as the course project for CS 241 (Foundations of Sequential Programs) at the University of Waterloo, Fall 2026.

## The language

WLP4 has 64-bit integers (`long`), pointers (`long*`), procedures, `if`/`while`, `new`/`delete`, and simple I/O (`println`, `putchar`, `getchar`). The program starts at `wain`, which takes either two numbers or an array and its length:

```c++
long sum(long* a, long n) {
  long total = 0;
  while (n > 0) {
    n = n - 1;
    total = total + *(a + n);
  }
  return total;
}

long wain(long* array, long length) {
  long* copy = NULL;
  copy = new long[length];
  *copy = sum(array, length);
  println(*copy);
  delete [] copy;
  return 0;
}
```

## How it works

The compiler is four programs connected by pipes. Each one reads the previous stage's output on standard input and prints `ERROR` on standard error if the program is invalid:

| Stage | File | What it does |
|---|---|---|
| Scanner | [`src/wlp4scan.cc`](src/wlp4scan.cc) | Splits the source into tokens (`ID`, `NUM`, `WHILE`, `PLUS`, …), taking the longest match each time |
| Parser | [`src/wlp4parse.cc`](src/wlp4parse.cc) | An SLR(1) parser with the WLP4 grammar and its parse tables built in. Turns the tokens into a parse tree |
| Type checker | [`src/wlp4type.cc`](src/wlp4type.cc) | Builds each procedure's symbol table, checks every expression's type (`long` or `long*`), and adds the types to the tree |
| Code generator | [`src/wlp4gen.cc`](src/wlp4gen.cc) | Turns the typed tree into ARM64 assembly |

## Building

```bash
make
```

That builds the four programs. Running `make clean` removes them.

## Using it

```bash
./wlp4scan < examples/sum.wlp4 | ./wlp4parse | ./wlp4type | ./wlp4gen > sum.asm
```

To assemble and run the result you need the CS 241 course tools (on the student Linux servers, or the course's web tools). Programs that use `new` or `delete` also need the course's `alloc.com` memory library linked last:

```bash
cs241.linkasm < sum.asm > sum.com
cs241.linker-striparmcom sum.com alloc.com > sum.bin
cs241.arm64emu -a sum.bin 5 10 20 7      # prints 42
```

## Examples

| File | What it does |
|---|---|
| [`examples/sum.wlp4`](examples/sum.wlp4) | Adds up an array with a helper procedure, using `new`/`delete` and `println` |
| [`examples/radix.wlp4`](examples/radix.wlp4) | Prints its first number in the base given by the second (2 to 36) |
| [`examples/mode.wlp4`](examples/mode.wlp4) | Returns the most common value in an array of numbers between -241 and 241 |

## Inside the code generator

- **Stack frames:** every procedure keeps a frame pointer in `x29`. Arguments sit above it (the caller pushes them), and the saved `x29`/`x30` and local variables sit below it. Procedures are labelled `F` + their name, so a WLP4 procedure called `print` can't clash with anything.
- **Expressions:** each expression leaves its value in `x0`. When an operator needs both sides, the left side waits in a spare register (`x11`–`x15`), or on the stack if the right side calls a procedure.
- **Pointers:** pointer arithmetic counts in 8-byte words, and pointer comparisons are unsigned, so large addresses don't look negative. `NULL` is `-65536`, which is outside memory, so using it crashes, as WLP4 requires.
- **Memory:** `new` and `delete` call the course's allocation library. `delete` on `NULL` does nothing, and a failed `new` gives back `NULL`.
- **Output:** `println` uses its own print routine, which divides by powers of 10 in a loop instead of making a recursive call per digit.

It also includes a few optimizations aimed at executing fewer instructions:

- constant folding (`2 * 3 + 1` is worked out by the compiler);
- skipping push/pop when an operand is a plain number or variable;
- building the numbers 1, 8 and 16 from a register instead of loading them;
- using the `ldur`/`stur` offset for `*(p + 3)`;
- testing `while` loops at the bottom so each pass takes one branch;
- only saving `x30` in procedures that call something.

Very large programs fall back to a long-jump form of `b.cond`, so branches always reach. The parse tree is built and freed with loops instead of recursion, so programs with thousands of statements don't overflow the stack.
