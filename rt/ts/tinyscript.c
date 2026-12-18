/* Tinyscript interpreter, forked for mUI.
 *
 * Copyright 2016-2021 Total Spectrum Software Inc.
 * Changes for mUI copyright the mUI authors, under the same license. See
 * the list of changes in tinyscript.h.
 *
 * +--------------------------------------------------------------------
 * ¦  TERMS OF USE: MIT License
 * +--------------------------------------------------------------------
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files
 * (the "Software"), to deal in the Software without restriction,
 * including without limitation the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
 * CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 * TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 * +--------------------------------------------------------------------
 */

//
// a very tiny scripting language
//

// define this to debug the interpreter itself; otherwise leave it out
//#define TSDEBUG

#define MAX_EXPR_LEVEL 5

#include <string.h>
#include <stdlib.h>
#include "tinyscript.h"

// where our data is stored
// value stack grows from the top of the area to the bottom
// symbol stack grows from the bottom up
static int arena_size;
static Byte *arena;

static Sym *symptr;
static Val *valptr;
static String parseptr;  // acts as instruction pointer

#ifdef VERBOSE_ERRORS
static const char *script_buffer;
static const char *err_base;   // mUI: the start of the string being parsed, so ErrorAt never reads before it
#endif

// arguments to functions
static Val fArgs[MAX_BUILTIN_PARAMS];
static Val fResult = 0;

// variables for parsing
static int curToken;  // what kind of token is current
static int tokenArgs; // number of arguments for this token
static String token;  // the actual string representing the token
static Val tokenVal;  // for symbolic tokens, the symbol's value
static Sym *tokenSym;
static int didReturn = 0;

#ifdef ARRAY_SUPPORT
static int ParseArrayDef(int saveStrings);
static int ParseArrayGet(Val *vp);
static int ParseArraySet(void);
#endif

// compare two Strings for equality
Val stringeq(String ai, String bi)
{
    const Byte *a, *b;
    int i, len;

    len = StringGetLen(ai);
    if (len != StringGetLen(bi)) {
        return 0;
    }
    a = StringGetPtr(ai);
    b = StringGetPtr(bi);
    for (i = 0; i < len; i++) {
        if (*a != *b) return 0;
        a++; b++;
    }
    return 1;
}

//
// Utility functions
//

// print a string
void
PrintString(String s)
{
    unsigned len = StringGetLen(s);
    const char *ptr = (const char *)StringGetPtr(s);
    while (len > 0) {
        outchar(*ptr);
        ptr++;
        --len;
    }
}

// print a newline
void
Newline(void)
{
    outchar('\n');
}

// print a number
// FIXME: should this be delegated to the application?
static void
PrintNumber(Val v)
{
    unsigned long x;
    unsigned base = 10;
    int prec = 1;
    int digits = 0;
    int c;
    char buf[32];
    
    if (v < 0) {
        outchar('-');
        x = -v;
    } else {
        x = v;
    }
    while (x > 0 || digits < prec) {
        c = x % base;
        x = x / base;
        if (c < 10) c += '0';
        else c = (c - 10) + 'a';
        buf[digits++] = c;
    }
    // now output
    while (digits > 0) {
        --digits;
        outchar(buf[digits]);
    }
}

// look up a symbol by name
static Sym *
LookupSym(String name)
{
    Sym *s;

    s = symptr;
    while ((intptr_t)s > (intptr_t)arena) {
        --s;
        if (stringeq(s->name, name)) {
            return s;
        }
    }
    return NULL;
}

static void
outcstr(const char *ptr)
{
    while (*ptr) {
        outchar(*ptr++);
    }
}

// return true if a character is in a string
static int charin(int c, const char *str)
{
    while (*str) {
        if (c == *str++) return 1;
    }
    return 0;
}

#ifdef VERBOSE_ERRORS
//
// some functions to print an error and return
//
static void ErrorAt() {
    const char* ptr = StringGetPtr(parseptr);
	// back up to beginning of statement
    while (ptr > err_base && !charin(*(ptr - 1), ";\n")) {
        ptr--;
    }
	outcstr(" in: ");
	// print until end of statement
	while (*ptr && !charin(*ptr, ";\n")) {
		outchar(*ptr);
		ptr++;
	}
	outchar('\n');
}
static int SyntaxError() {
    outcstr("syntax error");
    ErrorAt();
    return TS_ERR_SYNTAX;
}
static int ArgMismatch() {
    outcstr("argument mismatch");
    ErrorAt();
    return TS_ERR_BADARGS;
}
static int TooManyArgs() {
    outcstr("too many arguments");
    ErrorAt();
    return TS_ERR_TOOMANYARGS;
}
static int OutOfMem() {
    outcstr("out of memory");
    ErrorAt();
    return TS_ERR_NOMEM;
}
static int UnknownSymbol() {
    outcstr(": unknown symbol\n");
    return TS_ERR_UNKNOWN_SYM;
}
#ifdef ARRAY_SUPPORT
static int OutOfBounds() {
    outcstr("out of bounds");
    ErrorAt();
    return TS_ERR_OUTOFBOUNDS;
}
#endif
#else
#define SyntaxError() TS_ERR_SYNTAX
#define ArgMismatch() TS_ERR_BADARGS
#define TooManyArgs() TS_ERR_TOOMANYARGS
#define OutOfMem()    TS_ERR_NOMEM
#define UnknownSymbol() TS_ERR_UNKNOWN_SYM
#ifdef ARRAY_SUPPORT
#define OutOfBounds()   TS_ERR_OUTOFBOUNDS
#endif
#endif

//
// parse an expression or statement
//

#define TOK_SYMBOL 'A'
#define TOK_NUMBER 'N'
#define TOK_HEX_NUMBER 'X'
#define TOK_CHAR   'C'
#define TOK_STRING 'S'
#define TOK_IF     'i'
#define TOK_ELSE   'e'
#define TOK_ELSEIF 'l'
#define TOK_WHILE  'w'
#define TOK_PRINT  'p'
#define TOK_VAR    'v'
#define TOK_VARDEF 'V'
#ifdef ARRAY_SUPPORT
#define TOK_ARY        'y'
#define TOK_ARYDEF     'Y'
#endif
#define TOK_BUILTIN 'B'
#define TOK_BINOP  'o'
#define TOK_FUNCDEF 'F'
#define TOK_SYNTAX_ERR 'Z'
#define TOK_RETURN 'r'

static void ResetToken()
{
    StringSetLen(&token, 0);
    StringSetPtr(&token, StringGetPtr(parseptr));
}

//
// get next character from the program counter
// returns -1 on end of file
static int
GetChar()
{
    int c;
    unsigned len = StringGetLen(parseptr);
    const char *ptr;
    if (len == 0)
        return -1;
    ptr = StringGetPtr(parseptr);
    c = *ptr++;
    --len;

    StringSetPtr(&parseptr, ptr);
    StringSetLen(&parseptr, len);
    StringSetLen(&token, StringGetLen(token)+1);
    return c;
}

//
// peek n characters forward from the program counter
// returns -1 on end of file
static int
PeekChar(unsigned int n)
{
  if (StringGetLen(parseptr) <= n)
    return -1;
  return *(StringGetPtr(parseptr) + n);
}

// remove the last character read from the token
static void
IgnoreLastChar()
{
    StringSetLen(&token, StringGetLen(token)-1);
}

// remove the last character read from the token
static void
IgnoreFirstChar()
{
    StringSetPtr(&token, StringGetPtr(token) + 1);
    StringSetLen(&token, StringGetLen(token)-1);
}
//
// undo last getchar
//
static void
UngetChar()
{
    StringSetLen(&parseptr, StringGetLen(parseptr)+1);
    StringSetPtr(&parseptr, StringGetPtr(parseptr)-1);
    IgnoreLastChar();
}

// these appear in <ctypes.h> too, but
// we don't want macros and we don't want to
// drag in a table of character flags
static int isspace(int c)
{
    return (c == ' ') || (c == '\t') || (c == '\r');
}

static int isdigit(int c)
{
    return (c >= '0' && c <= '9');
}
static int ishexchar(int c)
{
    return (c >= '0' && c <= '9') || charin(c, "abcdefABCDEF");
}
static int islower(int c)
{
    return (c >= 'a' && c <= 'z');
}
static int isupper(int c)
{
    return (c >= 'A' && c <= 'Z');
}
static int isalpha(int c)
{
    return islower(c) || isupper(c);
}
static int isidpunct(int c)
{
    return charin(c, ":_");
}
static int isidentifier(int c)
{
    return isalpha(c) || isdigit(c) || isidpunct(c);
}

static int notquote(int c)
{
    return (c >= 0) && !charin(c, "\"\n");
}

static void
GetSpan(int (*testfn)(int))
{
    int c;
    do {
        c = GetChar();
    } while (testfn(c));
    if (c != -1) {
        UngetChar();
    }
}

static int
isoperator(int c) {
    return charin(c, "+-!/*%=<>&|^");
}

static int
isoperatorchar2(int c) {
    return charin(c, "=<>&|^");
}

static int
doNextToken(int israw)
{
    int c;
    int r = -1;
    Sym *sym = NULL;
    
    tokenSym = NULL;
    ResetToken();
    for(;;) {
        c = GetChar();
        if (isspace(c)) {
            ResetToken();
        } else {
            break;
        }
    }

    if (c == '#') {
        // comment
        do {
            c = GetChar();
        } while (c >= 0 && c != '\n');
        r = c;
    } else if (isdigit(c)) {
        if (c == '0' && charin(PeekChar(0), "xX") && ishexchar(PeekChar(1))) {
            GetChar();
            IgnoreFirstChar();
            IgnoreFirstChar();
            GetSpan(ishexchar);
            r = TOK_HEX_NUMBER;
        } else {
            GetSpan(isdigit);
            r = TOK_NUMBER;
        }
    } else if (c == '\'') {
      c = GetChar(); // get first
      if (c == '\\') GetChar();
      c = GetChar(); // get closing '
      // ignore ' on both sides
      if (c == '\'') {
        IgnoreFirstChar();
        IgnoreLastChar();
        r = TOK_CHAR;
      } else {
        r = TOK_SYNTAX_ERR;
      }
    } else if ( isalpha(c) ) {
        GetSpan(isidentifier);
        r = TOK_SYMBOL;
        // check for special tokens
        if (!israw) {
            tokenSym = sym = LookupSym(token);
            if (sym) {
                r = sym->type & 0xff;
                tokenArgs = (sym->type >> 8) & 0xff;
#ifdef ARRAY_SUPPORT
                if (r == ARRAY)
                    r = TOK_ARY;
                else
#endif
                if (r < '@')
                    r = TOK_VAR;
                tokenVal = sym->value;
            }
        }
    } else if (isoperator(c)) {
        GetSpan(isoperatorchar2);
        tokenSym = sym = LookupSym(token);
        if (sym) {
            r = sym->type;
            tokenVal = sym->value;
        } else {
            r = TOK_SYNTAX_ERR;
        }
    } else if (c == '{') {
        int bracket = 1;
        ResetToken();
        while (bracket > 0) {
            c = GetChar();
            if (c < 0) {
                return TOK_SYNTAX_ERR;
            }
            if (c == '}') {
                --bracket;
            } else if (c == '{') {
                ++bracket;
            }
        }
        IgnoreLastChar();
        r = TOK_STRING;
    } else if (c == '"') {
        ResetToken();
        GetSpan(notquote);
        c = GetChar();
        if (c < 0) return TOK_SYNTAX_ERR;
        IgnoreLastChar();
        r = TOK_STRING;
    } else {
        r = c;
    }
#ifdef TSDEBUG
    outcstr("Token[");
    outchar(r & 0xff);
    outcstr(" / ");
    PrintNumber(r);
    outcstr("] = ");
    PrintString(token);
    outchar('\n');
#endif
    curToken = r;
    return r;
}

static int NextToken() { return doNextToken(0); }
static int NextRawToken() { return doNextToken(1); }

// push a number on the result stack
// this stack grows down from the top of the arena

Val
Push(Val x)
{
    --valptr;
    if ((intptr_t)valptr < (intptr_t)symptr) {
        return OutOfMem();
    }
    *valptr = x;
	return TS_ERR_OK;
}

// pop a number off the result stack
Val
Pop()
{
    Val r = 0;
    if ((intptr_t)valptr < (intptr_t)(arena+arena_size)) {
        r = *valptr++;
    }
    return r;
}

// convert a string to a number
Val
StringToNum(String s)
{
    Val r = 0;
    int c;
    const Byte *ptr = StringGetPtr(s);
    int len = StringGetLen(s);
    while (len-- > 0) {
        c = *ptr++;
        if (!isdigit(c)) break;
        r = 10*r + (c-'0');
    }
    return r;
}

// convert a hex string to a number
Val
HexStringToNum(String s)
{
    Val r = 0;
    int c;
    const Byte *ptr = StringGetPtr(s);
    int len = StringGetLen(s);
    while (len-- > 0) {
        c = *ptr++;
        if (!ishexchar(c)) break;
        if (c <= '9')
            r = 16 * r + (c - '0');
        else if (c <= 'F')
            r = 16 * r + (c - 'A' + 10);
        else
            r = 16 * r + (c - 'a' + 10);
    }
    return r;
}

// define a symbol
Sym *
DefineSym(String name, int typ, Val value)
{
    Sym *s = symptr;

    if (StringGetPtr(name) == NULL) {
        return NULL;
    }
    symptr++;
    if ( (intptr_t)symptr >= (intptr_t)valptr) {
        //out of memory
        return NULL;
    }
    s->name = name;
    s->value = value;
    s->type = typ;
    return s;
}

static Sym *
DefineVar(String name)
{
    return DefineSym(name, INT, 0);
}

String
Cstring(const char *str)
{
    String x;
    
    StringSetLen(&x, strlen(str));
    StringSetPtr(&x, str);
    return x;
}

int
TinyScript_Define(const char *name, int typ, Val val)
{
    Sym *s;
    s = DefineSym(Cstring(name), typ, val);
    if (!s) return OutOfMem();
    return TS_ERR_OK;
}

extern int ParseExpr(Val *result);

// parse an expression list, and push the various results
// returns the number of items pushed, or a negative error
static int
ParseExprList(void)
{
    int err;
    int count = 0;
    int c;
    Val v;

    do {
        err = ParseExpr(&v);
        if (err != TS_ERR_OK) {
            return err;
        }
        err = Push(v);
        if (err != TS_ERR_OK) {
            return err;
        }
        count++;
        c = curToken;
        if (c == ',') {
            NextToken();
        }
    } while (c==',');
    return count;
}

int
ParseChar(Val *vp, String token)
{
  const Byte *ptr = StringGetPtr(token);
  if (ptr[0] == '\'') return SyntaxError();
  if (ptr[0] == '\\') {
    /* if (StringGetLen(token) != 2) return SyntaxError(); */
    if (ptr[1] == 'n') { *vp = '\n'; return TS_ERR_OK; }
    if (ptr[1] == 't') { *vp = '\t'; return TS_ERR_OK; }
    if (ptr[1] == 'r') { *vp = '\r'; return TS_ERR_OK; }
    if (ptr[1] == '\\') { *vp = '\\'; return TS_ERR_OK; }
    if (ptr[1] == '\'') { *vp = '\''; return TS_ERR_OK; }
    return SyntaxError();
  }
  if (ptr[0] >= ' ' && ptr[0] <= '~') { *vp = ptr[0]; return TS_ERR_OK; }
  return SyntaxError();
}

// mUI: string values.
// A string literal in an expression becomes a pointer to a copy in this pool,
// so a builtin receives a NUL-terminated string. The pool never frees, and a
// literal that is already there is reused, so the pool holds each distinct
// literal once, and two equal strings are the same number.
static char str_pool[TS_STRING_POOL];
static unsigned str_used;

static Val
InternString(String s)
{
    unsigned len = StringGetLen(s);
    const char *src = StringGetPtr(s);
    unsigned at = 0;

    while (at < str_used) {
        unsigned n = 0;
        while (str_pool[at + n]) n++;
        if (n == len && memcmp(str_pool + at, src, len) == 0) return (Val)(str_pool + at);
        at += n + 1;
    }
    if (str_used + len + 1 > sizeof str_pool) return 0;
    memcpy(str_pool + str_used, src, len);
    str_pool[str_used + len] = 0;
    at = str_used;
    str_used += len + 1;
    return (Val)(str_pool + at);
}

const char *
TinyScript_String(Val v)
{
    const char *p = (const char *)v;
    if (p >= str_pool && p < str_pool + str_used) return p;
    return 0;
}

// mUI: the host. It gives names and members to values that the language
// can't make, such as a widget. See tinyscript.h.
static const TinyScript_Host *host;

void
TinyScript_SetHost(const TinyScript_Host *h)
{
    host = h;
}

#define NAME_MAX_LEN 24

// copy the current token into buf as a C string; fails if it is too long
static int
TokenToName(char *buf)
{
    unsigned len = StringGetLen(token);
    if (len >= NAME_MAX_LEN) return SyntaxError();
    memcpy(buf, StringGetPtr(token), len);
    buf[len] = 0;
    return TS_ERR_OK;
}

// the current token is a name that no variable or function has: ask the host
static int
ResolveToken(Val *vp)
{
    char name[NAME_MAX_LEN];
    if (!host || !host->resolve || TokenToName(name) != TS_ERR_OK) return UnknownSymbol();
    if (!host->resolve(name, vp)) return UnknownSymbol();
    return TS_ERR_OK;
}

// read ".name" with the current token on the ".", and leave the token after
// the name as the current token
static int
ParseMemberName(char *buf)
{
    int err;
    if (NextRawToken() != TOK_SYMBOL) return SyntaxError();
    err = TokenToName(buf);
    if (err != TS_ERR_OK) return err;
    NextToken();
    return TS_ERR_OK;
}

#if TS_METHODS
// mUI: read "( args )" for a method call, with the current token on the "("
static int
ParseCallArgs(Val *args, int *nargs)
{
    int count = 0;
    int n;

    NextToken();
    if (curToken != ')') {
        count = ParseExprList();
        if (count < 0) return count;
    }
    if (curToken != ')') return SyntaxError();
    n = count;
    while (count > 0) {
        Val v = Pop();
        --count;
        if (count < MAX_BUILTIN_PARAMS) args[count] = v;
    }
    if (n > MAX_BUILTIN_PARAMS) return TooManyArgs();
    *nargs = n;
    NextToken();
    return TS_ERR_OK;
}
#endif

// "value.name = expr" or "value.name(args)" as a statement, with the current
// token on the "."
static int
ParseMemberStmt(Val base)
{
    char name[NAME_MAX_LEN];
    Val val;
    int err = ParseMemberName(name);
    if (err != TS_ERR_OK) return err;
    while (curToken == '.' && host && host->get) {      // mUI: a.b.member
        err = host->get(base, name, &base);
        if (err == TS_ERR_OK) err = ParseMemberName(name);
        if (err != TS_ERR_OK) return err;
    }
#if TS_METHODS
    if (curToken == '(' && host && host->call) {
        Val args[MAX_BUILTIN_PARAMS];
        int n = 0;
        err = ParseCallArgs(args, &n);
        if (err != TS_ERR_OK) return err;
        return host->call(base, name, n, args, &val);
    }
#endif
    if (StringGetPtr(token)[0] != '=' || StringGetLen(token) != 1) return SyntaxError();
    NextToken();
    err = ParseExpr(&val);
    if (err != TS_ERR_OK) return err;
    if (!host || !host->set) return SyntaxError();
    return host->set(base, name, val);
}

static int ParseString(String str, int saveStrings, int topLevel);

// parse a function call
// this may be a builtin (if script == NULL)
// or a user defined script

static int
ParseFuncCall(Cfunc op, Val *vp, UserFunc *uf)
{
    int paramCount = 0;
    int expectargs;
    int c;

    if (uf) {
        expectargs = uf->nargs;
    } else {
        expectargs = tokenArgs & 15;
    }
    c = NextToken();
    if (c != '(') return SyntaxError();
    c = NextToken();
    if (c != ')') {
        paramCount = ParseExprList();
        c = curToken;
        if (paramCount < 0) return paramCount;
    }
    if (c!=')') {
        return SyntaxError();
    }
    // make sure the right number of params is on the stack
    if (paramCount > expectargs || paramCount < expectargs - (uf ? 0 : tokenArgs >> 4)) {  // mUI: optional ones
        return ArgMismatch();
    }
    // we now have "paramCount" items pushed on to the stack
    // pop em off
    for (c = paramCount; c < MAX_BUILTIN_PARAMS; c++) fArgs[c] = 0;
    while (paramCount > 0) {
        --paramCount;
        fArgs[paramCount] = Pop();
    }
    if (uf) {
        // need to invoke the script here
        // set up an environment for the script
        int i;
        int err;
        Sym* savesymptr = symptr;
        for (i = 0; i < expectargs; i++) {
            DefineSym(uf->argName[i], INT, fArgs[i]);
        }
        didReturn = 0;
        fResult = 0;        // mUI: a function that doesn't return gives back 0, not the last result
        err = ParseString(uf->body, 0, 0);
        didReturn = 0;
        *vp = fResult;
        symptr = savesymptr;
        return err;
    } else {
        *vp = op(fArgs[0], fArgs[1], fArgs[2], fArgs[3]);
    }
    NextToken();
    return TS_ERR_OK;
}

// parse a primary value; for now, just a number
// or variable
// returns 0 if valid, non-zero if syntax error
// puts result into *vp
static int
ParsePrimary0(Val *vp)
{
    int c;
    int err;
    
    c = curToken;
    if (c == '(') {
        NextToken();
        err = ParseExpr(vp);
        if (err == TS_ERR_OK) {
            c = curToken;
            if (c == ')') {
                NextToken();
                return TS_ERR_OK;
            }
        }
        return err;
    } else if (c == TOK_NUMBER) {
        *vp = StringToNum(token);
        NextToken();
        return TS_ERR_OK;
    } else if (c == TOK_HEX_NUMBER) {
        *vp = HexStringToNum(token);
        NextToken();
        return TS_ERR_OK;
    } else if (c == TOK_STRING) {
        *vp = InternString(token);
        if (!*vp) return OutOfMem();
        NextToken();
        return TS_ERR_OK;
    } else if (c == TOK_CHAR) {
      err = ParseChar(vp, token);
      NextToken();
      return err;
    } else if (c == TOK_VAR) {
#if TS_BIND
        TinyScript_var_reads++;
#endif
        *vp = tokenVal;
        NextToken();
        return TS_ERR_OK;
#ifdef ARRAY_SUPPORT
    } else if (c == TOK_ARY) {
        return ParseArrayGet(vp);
#endif
    } else if (c == TOK_BUILTIN) {
        Cfunc cop = (Cfunc)tokenVal;
        return ParseFuncCall(cop, vp, NULL);
    } else if (c == USRFUNC) {
        Sym *sym = tokenSym;
        if (!sym) return SyntaxError();
        err = ParseFuncCall(NULL, vp, (UserFunc *)sym->value);
        NextToken();
        return err;
    } else if (c == TOK_SYMBOL) {
        // mUI: a name that nothing defines may be the host's, such as an element
        err = ResolveToken(vp);
        if (err == TS_ERR_OK) NextToken();
        return err;
    } else if ( (c & 0xff) == TOK_BINOP ) {
        // unary operator
        Opfunc op = (Opfunc)tokenVal;
        Val v;
        NextToken();
        err = ParseExpr(&v);
        if (err == TS_ERR_OK) {
            *vp = op(0, v);
        }
        return err;
    } else {
        return SyntaxError();
    }
}

// mUI: a primary value, and then any ".member" and ".method(args)" after it
static int
ParsePrimary(Val *vp)
{
    int err = ParsePrimary0(vp);
    while (err == TS_ERR_OK && curToken == '.' && host) {
        char name[NAME_MAX_LEN];
        Val base = *vp;
        err = ParseMemberName(name);
        if (err != TS_ERR_OK) return err;
#if TS_METHODS
        if (curToken == '(' && host->call) {
            Val args[MAX_BUILTIN_PARAMS];
            int n = 0;
            err = ParseCallArgs(args, &n);
            if (err != TS_ERR_OK) return err;
            *vp = 0;
            err = host->call(base, name, n, args, vp);
            continue;
        }
#endif
        if (!host->get) return SyntaxError();
        err = host->get(base, name, vp);
    }
    return err;
}

// parse a level n expression
// level 0 is the lowest level (highest precedence)
// result goes in *vp
static int
ParseExprLevel(int max_level, Val *vp)
{
    int err = TS_ERR_OK;
    int c;
    Val lhs;
    Val rhs;
    
    lhs = *vp;
    c = curToken;
    while ( (c & 0xff) == TOK_BINOP ) {
        Opfunc op;
        int level = (c>>8) & 0xff;
        if (level > max_level) break;
        op = (Opfunc)tokenVal;
        NextToken();
        err = ParsePrimary(&rhs);
        if (err != TS_ERR_OK) return err;
        c = curToken;
        while ( (c&0xff) == TOK_BINOP ) {
            int nextlevel = (c>>8) & 0xff;
            if (level <= nextlevel) break;
            err = ParseExprLevel(nextlevel, &rhs);
            if (err != TS_ERR_OK) return err;
            c = curToken;
        }
        lhs = op(lhs, rhs);
    }
    *vp = lhs;
    return err;
}

int
ParseExpr(Val *vp)
{
    int err;

    err = ParsePrimary(vp);
    if (err == TS_ERR_OK) {
        err = ParseExprLevel(MAX_EXPR_LEVEL, vp);
    }
    return err;
}

static char *
stack_alloc(int len)
{
    int mask = sizeof(Val)-1;
    intptr_t base;
    
    len = (len + mask) & ~mask;
    base = ((intptr_t)valptr) - len;
    if (base < (intptr_t)symptr) {
        return NULL;
    }
    valptr = (Val *)base;
    return (char *)base;
}

static String
DupString(String orig)
{
    String x;
    char *ptr;
    unsigned len = StringGetLen(orig);
    ptr = stack_alloc(len);
    if (ptr) {
        memcpy(ptr, StringGetPtr(orig), len);
    }
    StringSetLen(&x, len);
    StringSetPtr(&x, ptr);
    return x;
}

static int ParseString(String str, int saveStrings, int topLevel);

//
// this is slightly different in that it may return the non-erro TS_ERR_ELSE
// to signify that the condition was false
//
static int ParseIf(int saveStrings)
{
    (void)saveStrings;
    String then;
    Val cond;
    int c;
    int err;
    
    NextToken();
    err = ParseExpr(&cond);
    if (err != TS_ERR_OK) {
        return err;
    }
    if (curToken != TOK_STRING) {
        return SyntaxError();
    }
    then = token;
    c = NextToken();
    if (cond) {
        err = ParseString(then, 0, 0);
        while (c == TOK_ELSEIF || c == TOK_ELSE) {
            if (c == TOK_ELSEIF) {
                while (c != '{') {
                    c = GetChar();
                    if (c < 0) {
                        return SyntaxError();
                    }
                }
                UngetChar();
            }
            NextToken();
            if (curToken != TOK_STRING) {
                return SyntaxError();
            }
            c = NextToken();
        }
    } else if (c == TOK_ELSE) {
        if (NextToken() != TOK_STRING) {
            return SyntaxError();
        }
        then = token;
        NextToken();
        err = ParseString(then, 0, 0);
    } else if (c == TOK_ELSEIF) {
        return ParseIf(0);
    }
    if (err == TS_ERR_OK && !cond) err = TS_ERR_OK_ELSE;
    return err;
}

static int
ParseVarList(UserFunc *uf, int saveStrings)
{
    int c;
    int nargs = 0;
    c = NextRawToken();
    for(;;) {
        if (c == TOK_SYMBOL) {
            String name = token;
            if (saveStrings) {
                name = DupString(name);
            }
            if (nargs >= MAX_BUILTIN_PARAMS) {
                return TooManyArgs();
            }
            uf->argName[nargs] = name;
            nargs++;
            c = NextToken();
            if (c == ')') break;
            if (c == ',') {
                c = NextToken();
            }
        } else if (c == ')') {
            break;
        } else {
            return SyntaxError();
        }
    }
    uf->nargs = nargs;
    return nargs;
}

static int
ParseFuncDef(int saveStrings)
{
    Sym *sym;
    String name;
    String body;
    int c;
    int nargs = 0;
    UserFunc *uf;
    
    c = NextRawToken(); // do not interpret the symbol
    if (c != TOK_SYMBOL) return SyntaxError();
    name = token;
    c = NextToken();
    uf = (UserFunc *)stack_alloc(sizeof(*uf));
    if (!uf) return OutOfMem();
    uf->nargs = 0;
    if (c == '(') {
        nargs = ParseVarList(uf, saveStrings);
        if (nargs < 0) return nargs;
        c = NextToken();
    }
    if (c != TOK_STRING) return SyntaxError();
    body = token;

    if (saveStrings) {
        // copy the strings into safe memory
        name = DupString(name);
        body = DupString(body);
    }
    uf->body = body;
    sym = DefineSym(name, USRFUNC | (nargs<<8), (intptr_t)uf);
    if (!sym) return OutOfMem();
    NextToken();
    return TS_ERR_OK;
}

#ifdef ARRAY_SUPPORT
// mUI: parse "[ expr ]" with the current token on the "[", and leave the
// token after the "]" as the current token
static int
ParseIndex(Val *ixp)
{
    int err;

    NextToken();
    err = ParseExpr(ixp);
    if (err != TS_ERR_OK) return err;
    if (curToken != ']') return SyntaxError();
    NextToken();
    return TS_ERR_OK;
}

// assign a value or list of values to an array
static int
ArrayAssign(Val* ary, Val ix)
{
    int err;
    Val val;
    do {
        if (ix < 0 || ix >= ary[0]) {
            return OutOfBounds();
        }
        NextToken();
        err = ParseExpr(&val);
        if (err != TS_ERR_OK) {
            return err;
        }
        ary[ix + 1] = val;
        ix++;
    } while (curToken == ',');
    return TS_ERR_OK;
}

// handle defining an array
static int
ParseArrayDef(int saveStrings)
{
    String name;
    int c;
    int err;
    Val len;

    c = NextRawToken();
    if (c != TOK_SYMBOL) {
        return SyntaxError();
    }
    name = token;
    c = NextToken();

    if (c == ';' || c == '\n') {
        Sym* sym = LookupSym(name);
		// symbol exists, and its value points to a valid array area
        if (sym && sym->value > (Val)valptr && sym->value + *((Val*)sym->value - 1) <= (Val)(arena + arena_size)) {
            sym->type = ARRAY;
            return TS_ERR_OK;
        }
        UngetChar();
        return SyntaxError();
    }

    if (saveStrings) {
        name = DupString(name);
    }
    if (c != '[') {
        return SyntaxError();
    }
    err = ParseIndex(&len);
    if (err != TS_ERR_OK) {
        return err;
    }
    if (len < 0 || len >= arena_size / (int)sizeof(Val)) return OutOfMem();    // mUI: a negative or huge length
    len++;
    if ( (intptr_t)symptr >= (intptr_t)(valptr - len)) {        
        return OutOfMem();
    }
    char *ary = stack_alloc(len * sizeof(Val));
    if (!ary) {
        return OutOfMem();
    }
    memset(ary, 0, len * sizeof(Val));
    ((Val*)ary)[0] = len - 1;
    tokenSym = DefineSym(name, ARRAY, (Val)ary);
    if (!tokenSym) {
        return OutOfMem();
    }
    if (StringGetPtr(token)[0] == '=' && StringGetLen(token) == 1) {
        return ArrayAssign((Val*)ary, 0);
    } else {
        return TS_ERR_OK;
    }
}

// handle setting an array value
static int 
ParseArraySet(void)
{
    int err;
    Val ix = 0;
    Val* ary = (Val*)tokenVal;
    int c = NextToken();
    if (c == '[')
    {
        err = ParseIndex(&ix);
        if (err != TS_ERR_OK) {
            return err;
        }
    }
    if (StringGetPtr(token)[0] != '=' || StringGetLen(token) != 1) {
        return SyntaxError();
    }
    return ArrayAssign(ary, ix);
}

// handle getting an array value
static int
ParseArrayGet(Val *vp)
{
    Val* ary = (Val*)tokenVal;
    int c = NextToken();
#if TS_BIND
    TinyScript_var_reads++;
#endif
    if (c == '[') {
        Val ix;
        int err = ParseIndex(&ix);
        if (err != TS_ERR_OK) {
            return err;
        }
        if (ix < -1 || ix >= ary[0]) {
            return OutOfBounds();
        }
        *vp = ary[ix + 1];
    } else {
        // if no brackets, then return the pointer to the array
        // needed for passing to C functions
        *vp = (Val)ary;
    }
    return TS_ERR_OK;
}
#endif  // ARRAY

// handle print statement
static int
ParsePrint(int saveStrings)
{
    (void)saveStrings;
    int c;
    int err = TS_ERR_OK;

print_more:
    c = NextToken();
    if (c == TOK_STRING) {
        PrintString(token);
        NextToken();
    } else {
        Val val;
        err = ParseExpr(&val);
        if (err != TS_ERR_OK) {
            return err;
        }
        PrintNumber(val);
    }
    if (curToken == ',') {
        goto print_more;
    }
    Newline();
    return err;
}

static int
ParseReturn(int saveStrings)
{
    (void)saveStrings;
    int err;
    NextToken();
    err = ParseExpr(&fResult);
    // terminate the script
    StringSetLen(&parseptr, 0);
    didReturn = 1;
    return err;
}

static int
ParseWhile(int saveStrings)
{
    (void)saveStrings;
    int err;
    String savepc = parseptr;
#if TS_LOOP_LIMIT
    unsigned laps = 0;
#endif

again:
    err = ParseIf(0);
    if (err == TS_ERR_OK_ELSE || didReturn) {
        return TS_ERR_OK;
    } else if (err == TS_ERR_OK) {
#if TS_LOOP_LIMIT
        if (++laps >= TS_LOOP_LIMIT) return TS_ERR_STOPPED;
#endif
        parseptr = savepc;
        goto again;
    }
    return err;
}

//
// parse one statement
// 1 is true if we need to save strings we encounter (we've been passed
// a temporary string)
//
static int
ParseStmt(int saveStrings)
{
    int c;
    String name;
    Val val;
    int err = TS_ERR_OK;

    if (TinyScript_Stop())
    {
        return TS_ERR_STOPPED;
    }

    if (didReturn)
    {
        do {
            c = GetChar();
        } while (c >= 0 && c != '\n' && c != ';' && c != '}');
        UngetChar();
        NextToken();
        return TS_ERR_OK;
    }
    
    c = curToken;
    
    if (c == TOK_VARDEF) {
        // a definition var a=x
        c=NextRawToken(); // we want to get VAR_SYMBOL directly
        if (c != TOK_SYMBOL) return SyntaxError();
        if (saveStrings) {
            name = DupString(token);
        } else {
            name = token;
        }
        tokenSym = DefineVar(name);
        if (!tokenSym) {
            return TS_ERR_NOMEM;
        }
        c = TOK_VAR;
        /* fall through */
    }
    if (c == TOK_VAR) {
        // is this a=expr?
        Sym *s;
        name = token;
        s = tokenSym;
        c = NextToken();
        if (c == '.' && s) return ParseMemberStmt(s->value);     // mUI: var.member = expr
        // we expect the "=" operator
        // verify that it is "="
        if (StringGetPtr(token)[0] != '=' || StringGetLen(token) != 1) {
            return SyntaxError();
        }
        if (!s) {
#ifdef VERBOSE_ERRORS
            PrintString(name);
#endif
            return UnknownSymbol(); // unknown symbol
        }
        NextToken();
        err = ParseExpr(&val);
        if (err != TS_ERR_OK) {
            return err;
        }
        s->value = val;
#ifdef ARRAY_SUPPORT
    } else if (c == TOK_ARY) {
        err = ParseArraySet();
#endif
    } else if (c == TOK_BUILTIN || c == USRFUNC) {
        err = ParsePrimary(&val);
        return err;
    } else if (c == TOK_SYMBOL) {
        // mUI: name.member = expr, where the host defines the name
        err = ResolveToken(&val);
        if (err != TS_ERR_OK) return err;
        if (NextToken() != '.') return SyntaxError();
        return ParseMemberStmt(val);
    } else if (tokenSym && tokenVal && (c & 0xff) != TOK_BINOP) {   // mUI: an operator is not a statement
        int (*func)(int) = (void *)tokenVal;
        err = (*func)(saveStrings);
    } else {
        return SyntaxError();
    }
    if (err == TS_ERR_OK_ELSE) {
        err = TS_ERR_OK;
    }
    return err;
}

static int ParseStringInner(String str, int saveStrings, int topLevel);

static int
ParseString(String str, int saveStrings, int topLevel)
{
    const char *save = err_base;
    int err;
    err_base = StringGetPtr(str);
    err = ParseStringInner(str, saveStrings, topLevel);
    err_base = save;
    return err;
}

static int
ParseStringInner(String str, int saveStrings, int topLevel)
{
    String savepc = parseptr;
    Sym* savesymptr = symptr;
    int c;
    int r;
    
    parseptr = str;
    for(;;) {
        c = NextToken();
        while (c == '\n' || c == ';') {
            c = NextToken();
        }
        if (c < 0) break;
        r = ParseStmt(saveStrings);
        if (r != TS_ERR_OK) return r;
        c = curToken;
        if (c == '\n' || c == ';' || c < 0) {
            /* ok */
        } else {
            return SyntaxError();
        }
    }
    parseptr = savepc;
    if (!topLevel) {
        // restore variable context
        symptr = savesymptr;
    }
    return TS_ERR_OK;
}

//
// builtin functions
//
// mUI: a script can't crash the device. Arithmetic wraps, dividing by zero
// gives 0, and a shift by too many places gives 0.
static Val prod(Val x, Val y) { return (Val)((uintptr_t)x * (uintptr_t)y); }
static Val quot(Val x, Val y) { return y == 0 ? 0 : y == -1 ? (Val)(0 - (uintptr_t)x) : x/y; }
static Val mod(Val x, Val y) { return (y == 0 || y == -1) ? 0 : x%y; }
static Val sum(Val x, Val y) { return (Val)((uintptr_t)x + (uintptr_t)y); }
static Val diff(Val x, Val y) { return (Val)((uintptr_t)x - (uintptr_t)y); }
static Val bitand(Val x, Val y) { return x&y; }
static Val bitor(Val x, Val y) { return x|y; }
static Val bitxor(Val x, Val y) { return x^y; }
static Val shl(Val x, Val y) { return (y < 0 || y >= (Val)(8 * sizeof(Val))) ? 0 : (Val)((uintptr_t)x << y); }
static Val shr(Val x, Val y) { return (y < 0 || y >= (Val)(8 * sizeof(Val))) ? (x < 0 ? -1 : 0) : x>>y; }
static Val equals(Val x, Val y) { return x==y; }
static Val ne(Val x, Val y) { return x!=y; }
static Val lt(Val x, Val y) { return x<y; }
static Val le(Val x, Val y) { return x<=y; }
static Val gt(Val x, Val y) { return x>y; }
static Val ge(Val x, Val y) { return x>=y; }

#if TS_BIND || TS_ON
// mUI: the target of "bind" and "on": a variable or a host name, then ".name"
static int
ParseTarget(Val *basep, char *name)
{
    int c = NextToken();
    int err;
    if (c == TOK_VAR) {
        *basep = tokenVal;
    } else if (c == TOK_SYMBOL) {
        err = ResolveToken(basep);
        if (err != TS_ERR_OK) return err;
    } else {
        return SyntaxError();
    }
    if (NextToken() != '.') return SyntaxError();
    return ParseMemberName(name);
}
#endif

#if TS_BIND
// bind element.member = expression
// The host keeps the expression and evaluates it again whenever it likes, with
// TinyScript_Eval(), and writes the result to the member.
static int
ParseBind(int saveStrings)
{
    char name[NAME_MAX_LEN];
    String text;
    Val base, member, expr;
    const char *p;
    unsigned n = 0;
    int err = ParseTarget(&base, name);

    (void)saveStrings;
    if (err != TS_ERR_OK) return err;
    if (StringGetPtr(token)[0] != '=' || StringGetLen(token) != 1) return SyntaxError();
    // the expression is the rest of the line
    p = StringGetPtr(parseptr);
    while (n < StringGetLen(parseptr) && p[n] != '\n' && p[n] != ';') n++;
    StringSetLen(&text, n);
    StringSetPtr(&text, p);
    expr = InternString(text);
    StringSetLen(&text, (unsigned)strlen(name));
    StringSetPtr(&text, name);
    member = InternString(text);
    if (!expr || !member) return OutOfMem();
    StringSetPtr(&parseptr, p + n);
    StringSetLen(&parseptr, StringGetLen(parseptr) - n);
    NextToken();
    if (!host || !host->bind) return SyntaxError();
    return host->bind(base, (const char *)member, (const char *)expr);
}
#endif

#if TS_ON
// on element.event { body }
// The host makes the body a function and calls it when the event happens.
static int
ParseOn(int saveStrings)
{
    char name[NAME_MAX_LEN];
    Val base;
    int err = ParseTarget(&base, name);

    (void)saveStrings;
    if (err != TS_ERR_OK) return err;
    if (curToken != TOK_STRING) return SyntaxError();
    {
        const char *body = StringGetPtr(token);
        unsigned len = StringGetLen(token);
        if (!host || !host->on) return SyntaxError();
        // The host may run a script of its own to make the function, and that
        // restores the parse position, so call it before the next token.
        err = host->on(base, name, body, len);
        if (err != TS_ERR_OK) return err;
        NextToken();
        return TS_ERR_OK;
    }
}
#endif

#if TS_BIND
int TinyScript_var_reads;
#endif

// mUI: evaluates one expression, such as the text that a bind statement kept
int
TinyScript_Eval(const char *text, Val *out)
{
    String savepc = parseptr;
    String savetoken = token;
    int savecur = curToken;
    int saveargs = tokenArgs;
    Val saveval = tokenVal;
    Sym *savesym = tokenSym;
    Sym *savesymptr = symptr;
    Val *savevalptr = valptr;
    int err;

    parseptr = Cstring(text);
    {
        const char *saveBase = err_base;
        err_base = text;
        NextToken();
        err = ParseExpr(out);
        if (err == TS_ERR_OK && curToken >= 0 && curToken != '\n' && curToken != ';') err = SyntaxError();
        err_base = saveBase;
    }
    symptr = savesymptr;
    valptr = savevalptr;
    parseptr = savepc;
    token = savetoken;
    curToken = savecur;
    tokenArgs = saveargs;
    tokenVal = saveval;
    tokenSym = savesym;
    return err;
}

static struct def {
    const char *name;
    int toktype;
    intptr_t val;
} defs[] = {
    // keywords
    { "if",    TOK_IF, (intptr_t)ParseIf },
    { "else",  TOK_ELSE, 0 },
    { "elseif",TOK_ELSEIF, 0 },
    { "while", TOK_WHILE, (intptr_t)ParseWhile },
    { "print", TOK_PRINT, (intptr_t)ParsePrint },
    { "var",   TOK_VARDEF, 0 },
    { "func",  TOK_FUNCDEF, (intptr_t)ParseFuncDef },
    { "return", TOK_RETURN, (intptr_t)ParseReturn },
#ifdef ARRAY_SUPPORT
    { "array", TOK_ARYDEF, (intptr_t)ParseArrayDef },
#endif
#if TS_BIND
    { "bind",  'b', (intptr_t)ParseBind },
#endif
#if TS_ON
    { "on",    'n', (intptr_t)ParseOn },
#endif
    // operators
    { "*",     BINOP(1), (intptr_t)prod },
    { "/",     BINOP(1), (intptr_t)quot },
    { "%",     BINOP(1), (intptr_t)mod },
    { "+",     BINOP(2), (intptr_t)sum },
    { "-",     BINOP(2), (intptr_t)diff },
    { "!",     BINOP(2), (intptr_t)equals },
    { "&",     BINOP(3), (intptr_t)bitand },
    { "|",     BINOP(3), (intptr_t)bitor },
    { "^",     BINOP(3), (intptr_t)bitxor },
    { ">>",    BINOP(3), (intptr_t)shr },
    { "<<",    BINOP(3), (intptr_t)shl },
    { "=",     BINOP(4), (intptr_t)equals },
    { "<>",    BINOP(4), (intptr_t)ne },
    { "<",     BINOP(4), (intptr_t)lt },
    { "<=",    BINOP(4), (intptr_t)le },
    { ">",     BINOP(4), (intptr_t)gt },
    { ">=",    BINOP(4), (intptr_t)ge },

    { NULL, 0, 0 }
};

int
TinyScript_Init(void *mem, int mem_size)
{
    int i;
    int err;
    
    str_used = 0;
    arena = (Byte *)mem;
    arena_size = mem_size;
    symptr = (Sym *)arena;
    valptr = (Val *)(arena + arena_size);
    for (i = 0; defs[i].name; i++) {
        err = TinyScript_Define(defs[i].name, defs[i].toktype, defs[i].val);
        if (err != TS_ERR_OK)
            return err;
    }
    return TS_ERR_OK;
}

int
TinyScript_Run(const char *buf, int saveStrings, int topLevel)
{
#ifdef VERBOSE_ERRORS
    script_buffer = buf;
#endif
    return ParseString(Cstring(buf), saveStrings, topLevel);
}
