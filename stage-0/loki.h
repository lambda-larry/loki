#ifndef LOKI_H
#define LOKI_H

#define LEN(X) (sizeof (X) / sizeof (X)[0])

#include <stdint.h>
#include <stddef.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef int8_t  i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

typedef float  f32;
typedef double f64;

#define PRIf32 "f"
#define PRIf64 "lf"

struct string {
	size_t length;
	const char *s;
};
#define lex_sv string
#define qbe_sv string

#define qbe_assert lk_assert

#define sv_c(x) (struct string){.s = x, .length = sizeof (x) - 1, }

extern bool sv_parse_i64(struct string sv, i64 *ret);
extern bool sv_eq(struct string lhs, struct string rhs);


#include "lex.h"

#define set_recurse(func) [[maybe_unused]] register typeof (func) *const recurse = func;

#define _da_realloc realloc
extern void *realloc(void *p, size_t size);

#define da_type(type, ...) struct __VA_ARGS__ {                                                     \
	size_t count;                                                                               \
	size_t capacity;                                                                            \
	type *data;                                                                                 \
}


#define da_append(list, item) do {                                                                  \
	if (0 == (list)->capacity) {                                                                \
		(list)->capacity = 16;                                                              \
		(list)->data     = _da_realloc((list)->data, sizeof (item) * (list)->capacity);     \
	}                                                                                           \
	if ((list)->count >= (list)->capacity) {                                                    \
		while ((list)->count >= (list)->capacity) {                                         \
			(list)->capacity *= 2;                                                      \
		}                                                                                   \
		(list)->data = _da_realloc((list)->data, sizeof (item) * (list)->capacity);         \
	}                                                                                           \
	(list)->data[(list)->count++] = (item);                                                     \
} while (false)


#include <stdio.h>


#if __STDC_VERSION__ < 202311L
#if defined(__GNUC__)
#define lk_unreachable __builtin_unreachable
#else
#define lk_unreachable() (void)0
#endif
#else
#define lk_unreachable unreachable
#endif

#if defined(__clang__) && __has_builtin(__builtin_debugtrap)
#define lk_debugtrap() __builtin_debugtrap()
#elif defined(__GNUC__)
#ifdef LC_ARCH_AMD64
#define lk_debugtrap() __asm__ volatile("int3")
#else
#define lk_debugtrap() __builtin_trap()
#endif
#else
#define lk_debugtrap()
#endif

#ifndef NDEBUG
#define lk_assert(cond, msg) do {                                                                   \
		if (!(cond)) {                                                                      \
			extern void _lk_assert(const char *, const char *, const char *, int);      \
			_lk_assert(msg, __func__, __FILE__, __LINE__);                              \
			lk_debugtrap();                                                             \
			lk_unreachable();                                                           \
		}                                                                                   \
	} while (false)
#else
#define lk_assert(...)
#endif

extern void log_init(FILE *out);
extern void log_fini(void);

extern void log_todo(const  char *restrict fmt, ...);
extern void log_debug(const char *restrict fmt, ...);
extern void log_trace(const char *restrict fmt, ...);
extern void log_info(const  char *restrict fmt, ...);
extern void log_warn(const  char *restrict fmt, ...);
extern void log_error(const char *restrict fmt, ...);
extern void log_fatal(const char *restrict fmt, ...);

#define log_todo_once(...) do {                                                                      \
	/* We introduce a new scope as __VA_ARGS__ might contain printed */                          \
	{                                                                                            \
		static bool printed = false;                                                         \
		if (printed)                                                                         \
			break;                                                                       \
												     \
		printed = true;                                                                      \
	}                                                                                            \
	log_todo(__VA_ARGS__);                                                                       \
} while (false)

extern void diag_token_note(struct token token, const char *fmt, ...);
extern void diag_token_info(struct token token, const char *fmt, ...);
extern void diag_token_warn(struct token token, const char *fmt, ...);
extern void diag_token_error(struct token token, const char *fmt, ...);

extern bool file_load_string(const char *filename, struct string *out);

enum type_kind : u32
{
	T_NONE,
	T_VOID,
	T_I08,
	T_I16,
	T_I32,
	T_I64,
	T_U08,
	T_U16,
	T_U32,
	T_U64,
	T_B08,
	T_B16,
	T_B32,
	T_B64,
	T_F16,
	T_F32,
	T_F64,
	T_FUNC,
};

enum type_mask : u32
{
	TM_NONE = 0u << T_NONE,
	TM_VOID = 1u << T_VOID,
	TM_I08  = 1u << T_I08,
	TM_I16  = 1u << T_I16,
	TM_I32  = 1u << T_I32,
	TM_I64  = 1u << T_I64,
	TM_U08  = 1u << T_U08,
	TM_U16  = 1u << T_U16,
	TM_U32  = 1u << T_U32,
	TM_U64  = 1u << T_U64,
	TM_B08  = 1u << T_B08,
	TM_B16  = 1u << T_B16,
	TM_B32  = 1u << T_B32,
	TM_B64  = 1u << T_B64,
	TM_F16  = 1u << T_F16,
	TM_F32  = 1u << T_F32,
	TM_F64  = 1u << T_F64,
	TM_FUNC = 1u << T_FUNC,

	TM_BOOL = 0
		| TM_B08
		| TM_B16
		| TM_B32
		| TM_B64
		,

	TM_INTEGER = 0
		   | TM_I08
		   | TM_I16
		   | TM_I32
		   | TM_I64
		   | TM_U08
		   | TM_U16
		   | TM_U32
		   | TM_U64
		   ,

	TM_IF_COND = 0
		   | TM_BOOL
		   | TM_INTEGER
		   ,

};

struct type {
	enum type_kind kind;
	da_type(struct type) params;
	struct type *return_type;
};

struct symtab {
	struct string symbol;
	i32 id;
	bool global;
	bool external;
	struct token  token;
	struct type   *type;
	struct symtab *parent;
	struct symtab *prev;
};

extern struct symtab *g_symtab_current;

extern struct symtab *symtab_alloc(void);
extern void symtab_reset(void);
extern void symtab_enter(void);
extern void symtab_close(void);

extern struct symtab *symtab_insert(struct token token, bool global, bool external, struct type *type);

extern bool symtab_find_scope_local(struct string symbol, struct symtab **ret);
extern bool symtab_find_scope_full(struct string symbol, struct symtab **ret);

enum ast_node_kind
{
	AST_NODE_NONE,
	AST_NODE_MODULE,
	AST_NODE_DECL_GVAR,
	AST_NODE_DECL_FUNC,
	AST_NODE_DECL_FUNC_PARAM,
	AST_NODE_STMT_LIST,
	AST_NODE_STMT_RET,
	AST_NODE_STMT_BREAK,
	AST_NODE_STMT_CONTINUE,
	AST_NODE_STMT_DECL_VAR,
	AST_NODE_STMT_EXPR,
	AST_NODE_STMT_IF,
	AST_NODE_STMT_LOOP,
	AST_NODE_EXPR_VAR,
	AST_NODE_EXPR_LIT_NUM,
	AST_NODE_EXPR_CALL,
	AST_NODE_EXPR_UN_PRE_NEG,
	AST_NODE_EXPR_UN_PRE_INC,
	AST_NODE_EXPR_UN_PRE_DEC,
	AST_NODE_EXPR_UN_POST_INC,
	AST_NODE_EXPR_UN_POST_DEC,
	AST_NODE_EXPR_BIN_ASS,
	AST_NODE_EXPR_BIN_COMP_ADD,
	AST_NODE_EXPR_BIN_COMP_SUB,
	AST_NODE_EXPR_BIN_COMP_MUL,
	AST_NODE_EXPR_BIN_COMP_SDIV,
	AST_NODE_EXPR_BIN_COMP_UDIV,
	AST_NODE_EXPR_BIN_COMP_SMOD,
	AST_NODE_EXPR_BIN_COMP_UMOD,
	AST_NODE_EXPR_BIN_COMP_BAND,
	AST_NODE_EXPR_BIN_COMP_BOR,
	AST_NODE_EXPR_BIN_COMP_BXOR,
	AST_NODE_EXPR_BIN_COMP_XLSHIFT,
	AST_NODE_EXPR_BIN_COMP_SRSHIFT,
	AST_NODE_EXPR_BIN_COMP_URSHIFT,
	AST_NODE_EXPR_BIN_ADD,
	AST_NODE_EXPR_BIN_SUB,
	AST_NODE_EXPR_BIN_MUL,
	AST_NODE_EXPR_BIN_SDIV,
	AST_NODE_EXPR_BIN_UDIV,
	AST_NODE_EXPR_BIN_UMOD,
	AST_NODE_EXPR_BIN_SMOD,
	AST_NODE_EXPR_BIN_BAND,
	AST_NODE_EXPR_BIN_BOR,
	AST_NODE_EXPR_BIN_BXOR,
	AST_NODE_EXPR_BIN_LAND,
	AST_NODE_EXPR_BIN_LOR,
	AST_NODE_EXPR_BIN_EQ,
	AST_NODE_EXPR_BIN_NE,
	AST_NODE_EXPR_BIN_SLE,
	AST_NODE_EXPR_BIN_SLT,
	AST_NODE_EXPR_BIN_SGE,
	AST_NODE_EXPR_BIN_SGT,
	AST_NODE_EXPR_BIN_ULE,
	AST_NODE_EXPR_BIN_ULT,
	AST_NODE_EXPR_BIN_UGE,
	AST_NODE_EXPR_BIN_UGT,
	AST_NODE_EXPR_BIN_XLSHIFT,
	AST_NODE_EXPR_BIN_SRSHIFT,
	AST_NODE_EXPR_BIN_URSHIFT,
	AST_NODE_EXPR_BIN_SEQ,
	AST_NODE_LAST,
};

struct ast_node {
	enum ast_node_kind kind;
	i32 id;

	struct lex lex_begin;
	struct lex lex_end;

	struct type type;

	struct symtab *symtab;

	// declaration
	bool         external;
	struct token type_identifier;
	struct token identifier;

	// literal
	struct token literal;

	// if/else/loop
	struct ast_node *expr_cond;
	struct ast_node *expr_updt;
	struct ast_node *t_stmt;
	struct ast_node *f_stmt;

	struct ast_node *loop;

	struct ast_node *stmt;
	struct ast_node *expr;
	struct ast_node *decl;

	struct ast_node *lhs;
	struct ast_node *rhs;

	struct ast_node *prev;
	struct ast_node *next;
};

extern bool parse_module(struct lex *lex, struct ast_node **ret);
extern bool parse_decl_func(struct lex *lex, struct ast_node **ret);
extern bool parse_stmt_loop(struct lex *lex, struct ast_node **ret);
extern bool parse_stmt_list(struct lex *lex, struct ast_node **ret);
extern bool parse_stmt_ret(struct lex *lex, struct ast_node **ret);
extern bool parse_stmt(struct lex *lex, struct ast_node **ret);
extern bool parse_expr(struct lex *lex, int precedence, struct ast_node **ret);

extern bool analyze_symbol(struct ast_node *node, bool *ok);
extern bool analyze_loop(struct ast_node *node, struct ast_node *ctx, bool *ok);
extern bool analyze_typecheck(struct ast_node *node, u32 mode, enum type_mask expected_typeset, void *info, bool *ok);

extern bool emit_qbe(struct ast_node *node, i32 mode, void *param_1, void *param_2, bool *ok);

#endif
