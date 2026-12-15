#pragma once

// TODO: Implement instructions

#include <stdbool.h>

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

#ifndef qbe_assert
#include <assert.h>
#define qbe_assert(cond, msg) assert(cond)
#endif

#ifndef qbe_realloc
#define qbe_realloc realloc
extern void *realloc(void *p, size_t size);
#endif

#ifndef qbe_da

#define qbe_da(type, ...) struct __VA_ARGS__ {                                                      \
	size_t count;                                                                               \
	size_t capacity;                                                                            \
	type *data;                                                                                 \
}


#define qbe_da_append(list, item) do {                                                              \
	if (0 == (list)->capacity) {                                                                \
		(list)->capacity = 16;                                                              \
		(list)->data     = qbe_realloc((list)->data, sizeof (item) * (list)->capacity);     \
	}                                                                                           \
	if ((list)->count >= (list)->capacity) {                                                    \
		while ((list)->count >= (list)->capacity) {                                         \
			(list)->capacity *= 2;                                                      \
		}                                                                                   \
		(list)->data = qbe_realloc((list)->data, sizeof (item) * (list)->capacity);         \
	}                                                                                           \
	(list)->data[(list)->count++] = (item);                                                     \
} while (false)


#endif


#ifndef qbe_sv
struct qbe_sv {
	size_t length;
	const char *s;
};
#endif



enum qbe_type
{
	QBE_BT_NONE    = 0,

	QBE_BT_WORD    = 'w',
	QBE_BT_LONG    = 'l',
	QBE_BT_SINGLE  = 's',
	QBE_BT_DOUBLE  = 'd',

	QBE_ET_NONE    = 0,

	QBE_ET_WORD    = 'w',
	QBE_ET_LONG    = 'l',
	QBE_ET_SINGLE  = 's',
	QBE_ET_DOUBLE  = 'd',

	QBE_ET_BYTE    = 'b',
	QBE_ET_HALF    = 'h',

	QBE_SUB_NONE   = 0,

	QBE_SUB_WORD   = 'w',
	QBE_SUB_LONG   = 'l',
	QBE_SUB_SINGLE = 's',
	QBE_SUB_DOUBLE = 'd',

	QBE_SUB_BYTE   = 'b',
	QBE_SUB_HALF   = 'h',

	QBE_SUB_IDENT  = 'x',

	QBE_ABI_NONE   = 0,

	QBE_ABI_WORD   = 'w',
	QBE_ABI_LONG   = 'l',
	QBE_ABI_SINGLE = 's',
	QBE_ABI_DOUBLE = 'd',

	QBE_ABI_UBYTE  = 'b',
	QBE_ABI_UHALF  = 'h',
	QBE_ABI_SBYTE  = 'B',
	QBE_ABI_SHALF  = 'H',

	QBE_ABI_IDENT  = 'x',

};

struct qbe_ident {
	bool global;
	u32  id;
	struct qbe_sv prefix;
};

struct qbe_type_struct_item {
	enum qbe_type type;
	i32 number;
	struct qbe_sv ident;
};

struct qbe_type_struct {
	struct qbe_sv name;
	i32 alignment;
	qbe_da(struct qbe_type_struct_item, qbe_type_struct_entries) items;
};

struct qbe_type_union {
	struct qbe_sv name;
	i32 alignment;
	qbe_da(struct qbe_type_struct_entries);
};

struct qbe_type_opaque {
	struct qbe_sv name;
	i32 alignment;
	i32 raw_size;
};

extern void qbe_typedef_struct_begin();
extern void qbe_typedef_struct_append();
extern void qbe_typedef_struct_end();

extern void qbe_typedef_union_begin();
extern void qbe_typedef_union_append();
extern void qbe_typedef_union_end();

struct qbe_linkage {
	bool export;
	bool thread;
	struct qbe_sv section_name;
	struct qbe_sv section_flag;
};

enum qbe_const_kind
{
	QBE_CONST_KIND_NUMBER,
	QBE_CONST_KIND_SINGLE_PRECISION_FLOAT,
	QBE_CONST_KIND_DOUBLE_PRECISION_FLOAT,
	QBE_CONST_KIND_IDENT,
};

struct qbe_const {
	enum qbe_const_kind kind;
	union {
		struct qbe_ident ident;
		i64 i64;
		f32 f32;
		f64 f64;
	};
};

enum qbe_data_kind
{
	QBE_DATA_KIND_IDENT,
	QBE_DATA_KIND_STR,
	QBE_DATA_KIND_CONST,
	QBE_DATA_KIND_SIZE,
};

struct qbe_data_item {
	enum qbe_type      type;
	enum qbe_data_kind kind;
	union {
		struct {
			struct qbe_ident ident;
			i32 offset;
		};
		struct qbe_sv string;
		struct qbe_const constant;
		i32 raw_size;
	};
};

struct qbe_data {
	struct qbe_linkage linkage;

	struct qbe_ident ident;
	i32 alignment;

	qbe_da(struct qbe_data_item);
};

struct qbe_abitype {
	enum qbe_type type;
	struct qbe_sv ident; //> gdb: .type == QBE_ABI_IDENT
};

struct qbe_param {
	struct qbe_abitype arg;
	struct qbe_sv      ident;
};

struct qbe_block;

struct qbe_function {
	struct qbe_linkage linkage;
	struct qbe_abitype return_type;

	struct qbe_ident ident;
	bool variadic;
	bool env;

	qbe_da(struct qbe_param) params;
	qbe_da(struct qbe_block) body;
};

struct qbe_module {
	qbe_da(struct qbe_function) funcs;
	qbe_da(struct qbe_data)     data;
};

enum qbe_value_kind
{
	QBE_VALUE_KIND_IDENT,
	QBE_VALUE_KIND_DECIMAL,
	QBE_VALUE_KIND_DP_FP,
	QBE_VALUE_KIND_SP_FP,
};

struct qbe_value {
	enum qbe_value_kind kind;
	enum qbe_type type;
	bool thread;
	bool external;
	union {
		struct qbe_const constant;
		struct qbe_ident ident;
	};
};

#define qbe_value_ident(t, id, ...) {                                                              \
	.kind         = QBE_VALUE_KIND_IDENT,                                                      \
	.type         = t,                                                                         \
	.ident.prefix = sv_c(id),                                                                  \
	__VA_ARGS__                                                                                \
}
#define qbe_value_ident_sv(t, id, ...) {                                                           \
	.kind         = QBE_VALUE_KIND_IDENT,                                                      \
	.type         = t,                                                                         \
	.ident.prefix = id,                                                                        \
	__VA_ARGS__                                                                                \
}
#define qbe_value_ident_id(t, ID, ...) {                                                           \
	.kind         = QBE_VALUE_KIND_IDENT,                                                      \
	.type         = t,                                                                         \
	.ident.id     = ID,                                                                        \
	__VA_ARGS__                                                                                \
}
#define qbe_value_decimal(t, value) {                                                              \
	.kind         = QBE_VALUE_KIND_DECIMAL,                                                    \
	.type         = t,                                                                         \
	.constant.i64 = value,                                                                     \
}

struct qbe_label {
	struct qbe_sv name;
	i32 id;
};

enum qbe_jmp_kind
{
	QBE_JMP_KIND_NONE,
	QBE_JMP_KIND_JMP,
	QBE_JMP_KIND_JNZ,
	QBE_JMP_KIND_RET,
	QBE_JMP_KIND_HLT,
};

struct qbe_jmp {
	enum qbe_jmp_kind kind;
	struct qbe_value value;

	struct qbe_label success;
	struct qbe_label failure;
};

struct qbe_inst;

struct qbe_block {
	struct qbe_label label;
	qbe_da(struct qbe_inst) inst;
	struct qbe_jmp jmp;
};

struct qbe_phi {
	struct qbe_label label;
	struct qbe_value value;
};

enum qbe_inst_kind
{
	QBE_INST_KIND_COMMENT,
	QBE_INST_KIND_STORE,
	QBE_INST_KIND_LOAD,
	QBE_INST_KIND_ALLOC,
	QBE_INST_KIND_ADD,
	QBE_INST_KIND_SUB,
	QBE_INST_KIND_MUL,
	QBE_INST_KIND_DIV,
	QBE_INST_KIND_UDIV,
	QBE_INST_KIND_REM,
	QBE_INST_KIND_UREM,
	QBE_INST_KIND_SAR,
	QBE_INST_KIND_SHR,
	QBE_INST_KIND_SHL,
	QBE_INST_KIND_COPY,
	QBE_INST_KIND_NEG,
	QBE_INST_KIND_BOR,
	QBE_INST_KIND_BAND,
	QBE_INST_KIND_BXOR,
	QBE_INST_KIND_CEQ,
	QBE_INST_KIND_CNE,
	QBE_INST_KIND_CSLE,
	QBE_INST_KIND_CSLT,
	QBE_INST_KIND_CSGE,
	QBE_INST_KIND_CSGT,
	QBE_INST_KIND_CULE,
	QBE_INST_KIND_CULT,
	QBE_INST_KIND_CUGE,
	QBE_INST_KIND_CUGT,
	QBE_INST_KIND_CALL,
	QBE_INST_KIND_PHI,
};

struct qbe_inst {
	enum qbe_inst_kind kind;
	union {
		struct qbe_value dst;
		struct qbe_sv comment;
	};
	union {
		struct {
			struct qbe_value lhs;
			struct qbe_value rhs;
		};
		struct qbe_value src;
		struct {
			struct qbe_value size;
			u32 alignment;
		};
		qbe_da(struct qbe_phi) phi;
		struct {
			bool env;
			u32 variadic;
			struct qbe_value name;
			qbe_da(struct qbe_value) param;
		} call;
	};
};

extern void qbe_emit_linkage(FILE *f, struct qbe_linkage linkage);
extern void qbe_emit_label(FILE *f, struct qbe_label label);
extern void qbe_emit_ident(FILE *f, struct qbe_ident identifier);
extern void qbe_emit_value(FILE *f, struct qbe_value value);
extern void qbe_emit_inst(FILE *f, const struct qbe_inst *inst);
extern void qbe_emit_block(FILE *f, const struct qbe_block *block, struct qbe_abitype return_type);
extern void qbe_emit_func(FILE *f, const struct qbe_function *func);
extern void qbe_emit_module(FILE *f, const struct qbe_module *module);
