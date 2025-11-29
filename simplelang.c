// simplelang.c
// Minimal SimpleLang -> 8-bit-assembly compiler (single-file reference)
// Build: gcc -o simplelang simplelang.c
// Usage: ./simplelang input.sl > out.asm

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define MAX_TOK_LEN 128
#define MAX_VARS 256
#define MAX_LABELS 1024

typedef enum {
  T_INT, T_IF, T_IDENT, T_NUM,
  T_ASSIGN, T_PLUS, T_MINUS, T_EQEQ,
  T_LPAREN, T_RPAREN, T_LBRACE, T_RBRACE,
  T_SEMI, T_EOF, T_UNKNOWN
} TokType;

typedef struct {
  TokType type;
  char text[MAX_TOK_LEN];
  int line;
} Token;

FILE *inf;
int line_no = 1;
Token curtok;

// ---------- simple symbol table ----------
typedef struct {
  char name[64];
  int addr; // memory address (byte)
} VarEntry;
VarEntry vars[MAX_VARS];
int var_count = 0;
int next_data_addr = 0x10; // starting data address

int get_var_addr(const char *name) {
  for (int i=0;i<var_count;i++) if (strcmp(vars[i].name,name)==0) return vars[i].addr;
  return -1;
}
int add_var(const char *name) {
  int a = get_var_addr(name);
  if (a!=-1) return a;
  if (var_count>=MAX_VARS) { fprintf(stderr,"Too many vars\n"); exit(1); }
  strncpy(vars[var_count].name, name, 63);
  vars[var_count].addr = next_data_addr++;
  var_count++;
  return vars[var_count-1].addr;
}

// ---------- lexer ----------
int peekc() {
  int c = fgetc(inf);
  if (c==EOF) return EOF;
  ungetc(c, inf);
  return c;
}
void next_token(Token *t) {
  int c;
  t->text[0] = '\0';
  t->line = line_no;
  // skip whitespace
  while ((c = fgetc(inf)) != EOF) {
    if (c=='\n') { line_no++; continue; }
    if (isspace(c)) continue;
    break;
  }
  if (c==EOF) { t->type = T_EOF; return; }

  if (isalpha(c) || c=='_') {
    int len = 0;
    t->text[len++] = c;
    while ((c = peekc()) != EOF && (isalnum(c) || c=='_')) {
      c = fgetc(inf);
      if (len < MAX_TOK_LEN-1) t->text[len++] = c;
    }
    t->text[len] = '\0';
    if (strcmp(t->text,"int")==0) t->type = T_INT;
    else if (strcmp(t->text,"if")==0) t->type = T_IF;
    else t->type = T_IDENT;
    return;
  }
  if (isdigit(c)) {
    int len = 0;
    t->text[len++] = c;
    while ((c = peekc()) != EOF && isdigit(c)) {
      c = fgetc(inf);
      if (len < MAX_TOK_LEN-1) t->text[len++] = c;
    }
    t->text[len] = '\0';
    t->type = T_NUM;
    return;
  }
  // operators / punctuation
  if (c == '=') {
    if (peekc() == '=') { fgetc(inf); t->type = T_EQEQ; strcpy(t->text,"=="); return; }
    t->type = T_ASSIGN; strcpy(t->text,"="); return;
  }
  if (c == '+') { t->type = T_PLUS; strcpy(t->text,"+"); return; }
  if (c == '-') { t->type = T_MINUS; strcpy(t->text,"-"); return; }
  if (c == '(') { t->type = T_LPAREN; strcpy(t->text,"("); return; }
  if (c == ')') { t->type = T_RPAREN; strcpy(t->text,")"); return; }
  if (c == '{') { t->type = T_LBRACE; strcpy(t->text,"{"); return; }
  if (c == '}') { t->type = T_RBRACE; strcpy(t->text,"}"); return; }
  if (c == ';') { t->type = T_SEMI; strcpy(t->text,";"); return; }

  // unknown
  t->type = T_UNKNOWN;
  t->text[0] = c; t->text[1] = '\0';
}

// helpers
void advance() { next_token(&curtok); }
void expect(TokType tt, const char *msg) {
  if (curtok.type != tt) {
    fprintf(stderr,"Parse error line %d: expected %s but got '%s'\n", curtok.line, msg, curtok.text);
    exit(1);
  }
}

// ---------- AST (very small, dynamic) ----------
typedef enum { N_DECL, N_ASSIGN, N_IF, N_BINOP, N_NUM, N_IDENT } NodeType;
typedef struct Node {
  NodeType type;
  char *name; // for decl/assign/ident
  int num;    // for number
  char op;    // for binop '+' or '-'
  struct Node *left;
  struct Node *right;
  struct Node **stmts; int stmt_count; // for if body
} Node;

Node *mk_node() { Node *n = calloc(1,sizeof(Node)); return n; }

Node *node_decl(const char *name) {
  Node *n = mk_node(); n->type = N_DECL; n->name = strdup(name); return n;
}
Node *node_assign(const char *name, Node *expr) {
  Node *n = mk_node(); n->type = N_ASSIGN; n->name = strdup(name); n->left = expr; return n;
}
Node *node_if(Node *l, Node *r, Node **stmts, int sc) {
  Node *n = mk_node(); n->type = N_IF; n->left = l; n->right = r; n->stmts = stmts; n->stmt_count = sc; return n;
}
Node *node_binop(char op, Node *l, Node *r) {
  Node *n = mk_node(); n->type = N_BINOP; n->op = op; n->left = l; n->right = r; return n;
}
Node *node_num(int v) { Node *n = mk_node(); n->type = N_NUM; n->num = v; return n; }
Node *node_ident(const char *name) { Node *n = mk_node(); n->type = N_IDENT; n->name = strdup(name); return n; }

// program list
Node **prog = NULL; int prog_count = 0;
void add_stmt(Node *n) {
  prog = realloc(prog, sizeof(Node*) * (prog_count+1));
  prog[prog_count++] = n;
}

// ---------- parser (recursive descent) ----------

Node *parse_expression(); // forward

Node *parse_term() {
  if (curtok.type == T_IDENT) {
    Node *n = node_ident(curtok.text); advance(); return n;
  }
  if (curtok.type == T_NUM) {
    int v = atoi(curtok.text); Node *n = node_num(v); advance(); return n;
  }
  fprintf(stderr,"Parse error line %d: expected ident/number but got '%s'\n", curtok.line, curtok.text);
  exit(1);
}

Node *parse_expression() {
  Node *left = parse_term();
  while (curtok.type == T_PLUS || curtok.type == T_MINUS) {
    char op = (curtok.type == T_PLUS) ? '+' : '-';
    advance();
    Node *right = parse_term();
    left = node_binop(op, left, right);
  }
  return left;
}

Node *parse_declaration() {
  // 'int' ident ';'
  advance(); // eat int
  if (curtok.type != T_IDENT) { fprintf(stderr,"Expected identifier after int\n"); exit(1); }
  char name[64]; strcpy(name, curtok.text);
  advance();
  expect(T_SEMI, ";");
  advance();
  add_var(name); // register var now
  return node_decl(name);
}

Node *parse_assignment() {
  // ident '=' expression ';'
  char name[64]; strcpy(name, curtok.text);
  advance();
  expect(T_ASSIGN, "=");
  advance();
  Node *expr = parse_expression();
  expect(T_SEMI, ";");
  advance();
  return node_assign(name, expr);
}

Node *parse_statement();

Node *parse_if() {
  // if ( expr == expr ) { statements }
  advance(); // eat if
  expect(T_LPAREN, "("); advance();
  Node *left = parse_expression();
  expect(T_EQEQ, "=="); advance();
  Node *right = parse_expression();
  expect(T_RPAREN, ")"); advance();
  expect(T_LBRACE, "{"); advance();
  // parse statements until '}'
  Node **stmts = NULL; int sc = 0;
  while (curtok.type != T_RBRACE && curtok.type != T_EOF) {
    Node *s = parse_statement();
    stmts = realloc(stmts, sizeof(Node*)*(sc+1));
    stmts[sc++] = s;
  }
  expect(T_RBRACE, "}");
  advance();
  return node_if(left, right, stmts, sc);
}

Node *parse_statement() {
  if (curtok.type == T_INT) return parse_declaration();
  if (curtok.type == T_IDENT) return parse_assignment();
  if (curtok.type == T_IF) return parse_if();
  fprintf(stderr,"Unknown statement at line %d: '%s'\n", curtok.line, curtok.text); exit(1);
}

void parse_program() {
  while (curtok.type != T_EOF) {
    Node *n = parse_statement();
    add_stmt(n);
  }
}

// ---------- codegen ----------
int label_count = 0;
int new_label() { return ++label_count; }

void emit_header(FILE *out) {
  // data section
  fprintf(out, "; generated by simplelang.c\n");
  fprintf(out, "; data section\n");
  for (int i=0;i<var_count;i++) {
    fprintf(out, "%s: .byte 0\n", vars[i].name);
  }
  fprintf(out, "\n; code section\n");
}

void emit_load_operand(FILE *out, Node *n, const char *reg) {
  // reg is "R0" or "R1"
  if (n->type == N_NUM) {
    fprintf(out, "LDI %s, %d\n", reg, n->num);
  } else if (n->type == N_IDENT) {
    int a = get_var_addr(n->name);
    if (a==-1) { fprintf(stderr,"Undefined variable %s\n", n->name); exit(1); }
    fprintf(out, "LD %s, [%s]\n", reg, n->name);
  } else {
    // expression: evaluate into R0 using temp R1
    // We'll generate into R0
    // Evaluate left
    if (n->type == N_BINOP) {
      emit_load_operand(out, n->left, "R0");
      emit_load_operand(out, n->right, "R1");
      if (n->op == '+') fprintf(out, "ADD R0, R1\n");
      else fprintf(out, "SUB R0, R1\n");
    } else {
      fprintf(stderr,"Unsupported operand in load\n"); exit(1);
    }
  }
}

void gen_stmt(FILE *out, Node *n);

void gen_if(FILE *out, Node *n) {
  int lbl = new_label();
  int lbl_end = new_label();
  // compute left and right into R0 and R1, then SUB R0,R1 ; JZ lbl
  emit_load_operand(out, n->left, "R0");
  emit_load_operand(out, n->right, "R1");
  fprintf(out, "SUB R0, R1\n");
  fprintf(out, "JZ LABEL_TRUE_%d\n", lbl);
  fprintf(out, "JMP LABEL_END_%d\n", lbl);
  fprintf(out, "LABEL_TRUE_%d:\n", lbl);
  for (int i=0;i<n->stmt_count;i++) gen_stmt(out, n->stmts[i]);
  fprintf(out, "LABEL_END_%d:\n", lbl);
}

void gen_assign(FILE *out, Node *n) {
  // n->name = expression n->left
  // evaluate expression into R0
  if (n->left->type == N_NUM) {
    fprintf(out, "LDI R0, %d\n", n->left->num);
  } else if (n->left->type == N_IDENT) {
    int a = get_var_addr(n->left->name);
    if (a==-1) { fprintf(stderr,"Undefined var %s\n", n->left->name); exit(1); }
    fprintf(out, "LD R0, [%s]\n", n->left->name);
  } else if (n->left->type == N_BINOP) {
    // compute left and right into R0, R1
    emit_load_operand(out, n->left, "R0"); // works recursively
  } else {
    fprintf(stderr,"Unsupported assign rhs\n"); exit(1);
  }
  // store into variable
  if (get_var_addr(n->name)==-1) { fprintf(stderr,"Assign to undeclared var %s\n", n->name); exit(1); }
  fprintf(out, "ST R0, [%s]\n", n->name);
}

void gen_stmt(FILE *out, Node *n) {
  if (n->type == N_DECL) {
    // already handled in data section
    return;
  } else if (n->type == N_ASSIGN) {
    gen_assign(out, n); return;
  } else if (n->type == N_IF) {
    gen_if(out, n); return;
  } else {
    fprintf(stderr,"Unknown node type in gen_stmt\n"); exit(1);
  }
}

void generate(FILE *out) {
  emit_header(out);
  for (int i=0;i<prog_count;i++) {
    gen_stmt(out, prog[i]);
  }
  fprintf(out, "HLT\n");
}

// ---------- main ----------
int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr,"Usage: %s input.sl > out.asm\n", argv[0]); return 1; }
  inf = fopen(argv[1],"r");
  if (!inf) { perror("open"); return 1; }
  next_token(&curtok);
  parse_program();
  // now we have vars registered during declarations. Generate code.
  FILE *out = stdout;
  generate(out);
  fclose(inf);
  return 0;
}
