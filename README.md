# SimpleLang Compiler for 8-bit CPU

## Project Overview
**SimpleLang** is a minimalistic high-level language designed for educational purposes to run on an 8-bit CPU. This project implements a compiler that translates SimpleLang code into 8-bit CPU assembly instructions.

The project helps understand:
- Compiler construction basics
- Lexical and syntax analysis
- Code generation for CPU
- 8-bit CPU architecture

---

## Features
- Supports **variable declarations**: `int a;`
- Supports **assignments**: `a = b + c;`
- Supports **arithmetic operations**: `+` and `-`
- Supports **conditionals**: `if (a == b) { ... }`
- Generates assembly code compatible with 8-bit CPU simulator

---

## Folder Structure
simplelang/
│
├── simplelang.c # Compiler source code in C
├── input.sl # Sample SimpleLang program
├── simplelang.exe # Compiled compiler
├── out.asm # Generated assembly (after running compiler)
└── README.md # Project documentation

---

## How to Run

1. **Compile the compiler**
```bash
gcc simplelang.c -o simplelang.exe
Write a SimpleLang program
Example input.sl:

int a;
int b;
a = 5;
b = a + 10;
if (b == 15) {
    a = a + 1;
}
Run the compiler

.\simplelang.exe input.sl > out.asm
View the generated assembly
notepad out.asm
Run the assembly on 8-bit CPU simulator (from https://github.com/lightcode/8bit-computer)

Example Assembly Output

LDI R0, 5
ST R0, [a]
LD R0, [a]
LDI R1, 10
ADD R0, R1
ST R0, [b]
LD R0, [b]
LDI R1, 15
SUB R0, R1
JZ LABEL_TRUE_1
JMP LABEL_END_1
LABEL_TRUE_1:
LD R0, [a]
LDI R1, 1
ADD R0, R1
ST R0, [a]
LABEL_END_1:
HLT
Notes
Ensure input.sl file is saved in UTF-8 without BOM to avoid parsing errors.

Only + and - arithmetic operations are supported.

Only equality checks == are supported in if statements.

No loops are supported in SimpleLang.

Authors
Karan Gupta – Compiler implementation, parser, and code generation