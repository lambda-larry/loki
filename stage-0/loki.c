#include "loki.h"
#include "lex.h"
#include "qbe.h"

#include <stdio.h>
#include <inttypes.h>

#define sv_c(x) (struct string){.s = x, .length = sizeof (x) - 1, }

static bool
sv_parse_i64(struct string sv, i64 *ret)
{
	i64 val  = 0;
	i64 base = 10;

	enum
	{
		SEP = '\'',
	};

	const char *p = sv.s;
	const char *e = sv.s + sv.length;

	if (0 == sv.length)
		return false;

	switch (*p) {
	default:          return false;
	case '0' ... '0': goto parse_xxx;
	case '1' ... '9': goto parse_hex;
	}

parse_xxx:

	switch (*++p) {
	case 'x' ... 'x': base = 16; p++; goto parse_hex;
	case 'b' ... 'b': base = 2;  p++; goto parse_hex;
	case 'o' ... 'o': base = 8;  p++; goto parse_hex;
	case '0' ... '9': base = 10;      goto parse_hex;
	case SEP ... SEP: base = 10;      goto parse_hex;
	}

parse_hex:
	if (p == e)
		goto done;

	switch (*p) {
	case '0' ... '9': val *= base; val += 00 + *p++ - '0'; goto parse_hex;
	case 'a' ... 'f': val *= base; val += 10 + *p++ - 'a'; goto parse_hex;
	case 'A' ... 'F': val *= base; val += 10 + *p++ - 'A'; goto parse_hex;
	case SEP ... SEP: val *= 1;    val += 00 + *p++ - SEP; goto parse_hex;
	}

done:
	*ret = val;

	return true;
}


extern void
qbe_emit_linkage(FILE *f, struct qbe_linkage linkage)
{
	if (linkage.export)
		fprintf(f, "export ");

	if (linkage.thread)
		fprintf(f, "thread ");

	if (linkage.section_name.length) {
		fprintf(f, "section \"%.*s\"",
			(int)linkage.section_name.length, linkage.section_name.s
		);
		if (linkage.section_flag.length) {
			fprintf(f, " \"%.*s\"",
				(int)linkage.section_flag.length, linkage.section_flag.s
			);
		}
		fprintf(f, "\n");
	}
}

extern void
qbe_emit_label(FILE *f, struct qbe_label label)
{
	fprintf(f, "@%.*s\n", (int)label.name.length, label.name.s);
}

extern void
qbe_emit_ident(FILE *f, struct qbe_ident identifier)
{
	fprintf(f, identifier.global ? "$" : "%%");
	if (identifier.prefix.length) {
		fprintf(f, "%.*s",
			(int)identifier.prefix.length, identifier.prefix.s
		);
	}
	fprintf(f, ".%"PRIu32, identifier.id);
}

extern void
qbe_emit_value(FILE *f, struct qbe_value value)
{
	switch (value.kind) {
	case QBE_VALUE_KIND_IDENT:   qbe_emit_ident(f,       value.ident);        break;
	case QBE_VALUE_KIND_DECIMAL: fprintf(f, "%"PRId64,   value.constant.i64); break;
	case QBE_VALUE_KIND_DP_FP:   fprintf(f, "s_%"PRIf32, value.constant.f32); break;
	case QBE_VALUE_KIND_SP_FP:   fprintf(f, "d_%"PRIf64, value.constant.f64); break;
	}
}

extern void
qbe_emit_inst(FILE *f, const struct qbe_inst *inst)
{
	switch (inst->kind) {
	case QBE_INST_KIND_COMMENT:
		if (0 == inst->comment.length)
			break;

		fprintf(f, "\t# %.*s\n", (int)inst->comment.length, inst->comment.s);
		break;
	case QBE_INST_KIND_STORE:
		fprintf(f, "\t");
		fprintf(f, "storew ");
		qbe_emit_value(f, inst->src);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->dst);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_LOAD:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c loadsw ", (int)inst->dst.type);
		qbe_emit_value(f, inst->src);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_ALLOC:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c alloc%"PRIu32" ", (int)inst->dst.type, inst->alignment);
		qbe_emit_value(f, inst->size);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_ADD:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c add ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_SUB:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c sub ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_MUL:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c mul ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_DIV:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c div ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_NEG:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c neg ", (int)inst->dst.type);
		qbe_emit_value(f, inst->src);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_COPY:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c copy ", (int)inst->dst.type);
		qbe_emit_value(f, inst->src);
		fprintf(f, "\n");
		break;
	}
}

extern void
qbe_emit_block(FILE *f, const struct qbe_block *block, struct qbe_abitype return_type)
{
	qbe_emit_label(f, block->label);

	for (size_t i = 0; i < block->inst.count; i++)
		qbe_emit_inst(f, &block->inst.data[i]);

	switch (block->jmp.kind) {
	case QBE_JMP_KIND_NONE:
		break;
	case QBE_JMP_KIND_JMP:
		fprintf(f, "\tjmp ");
		qbe_emit_label(f, block->jmp.success);
		fprintf(f, "\n");
		break;
	case QBE_JMP_KIND_JNZ:
		fprintf(f, "\tjnz ");
		qbe_emit_value(f, block->jmp.value);
		fprintf(f, ", ");
		qbe_emit_label(f, block->jmp.success);
		fprintf(f, ", ");
		qbe_emit_label(f, block->jmp.failure);
		fprintf(f, "\n");
		break;
	case QBE_JMP_KIND_RET:
		if (0 == block->jmp.value.type && return_type.type)
			fprintf(f, "\tret %"PRIi64"\n", block->jmp.value.constant.i64);
		else if (0 == block->jmp.value.type && 0 == return_type.type)
			fprintf(f, "\tret\n");
		else {
			fprintf(f, "\tret ");
			qbe_emit_value(f, block->jmp.value);
			fprintf(f, "\n");
		}
		break;
	case QBE_JMP_KIND_HLT:
		fprintf(f, "\thlt\n");
		break;
	}
}

extern void
qbe_emit_func(FILE *f, const struct qbe_function *func)
{
	qbe_emit_linkage(f, func->linkage);

	fprintf(f,
		"function %c $%.*s()\n",
		func->return_type.type,
		(int)func->ident.length, func->ident.s
	);
	fprintf(f, "{\n");
	for (size_t i = 0; i < func->body.count; i++)
		qbe_emit_block(f, &func->body.data[i], func->return_type);
	fprintf(f, "}\n");
}

extern int
main(int argc, const char *argv[argc])
{
	extern size_t strlen(const char *);

	log_init(stderr);


	const char *filename = argc > 1 ? argv[1] : "test/test.loki";
	struct string content = {};

	file_load_string(filename, &content);


	// {{{ lexer

	struct lex lexer = {
		.buf = content,
		.src_loc.filename.s      = filename,
		.src_loc.filename.length = strlen(filename),
	};
	struct lex checkpoint = lexer;

#if 0
	struct token token = {};
	while (lex(&lexer, &token)) {
		printf("%.*s:%d:%d: %.*s\n",
			(int)token.src_loc.filename.length,
			token.src_loc.filename.s,
			token.src_loc.line,
			token.src_loc.column,
			(int)token.sv.length,
			token.sv.s
		);
		diag_info(token, "yes lit {}, kind %i", token.type);
	}
#endif
	lexer = checkpoint;

	// }}}

	// {{{ parser

	struct ast_node *ast_func = {};

	log_info("parsing");
	parse_decl_func(&lexer, &ast_func);

	// }}}

	// {{{ QBE

	log_info("emiting");
	struct module {
		qbe_da(struct qbe_function) funcs;
	};

	struct module module = {};

	struct qbe_function func = {
		.linkage.export   = true,
		.ident            = ast_func->identifier.sv,
		.return_type.type = QBE_ABI_WORD,
	};

	struct qbe_block block = {
		 .label.name = sv_c("start"),
		 .jmp.kind   = QBE_JMP_KIND_RET,
	};

	struct ast_node *stmt = &ast_func->stmt[0];
	switch (stmt->kind) {
	case AST_NODE_STMT_DECL_VAR:
		struct qbe_value dst = qbe_value_ident_sv(QBE_BT_LONG, stmt->identifier.sv);

		struct qbe_inst inst = {
			.kind      = QBE_INST_KIND_ALLOC,
			.dst       = dst,
			.size      = qbe_value_decimal(QBE_BT_LONG, 4),
			.alignment = 4,
		};

		qbe_da_append(&block.inst, inst);

		if (!stmt->expr)
			break;

		switch (stmt->expr->kind) {
		case AST_NODE_EXPR_LIT_NUM:
			struct qbe_inst inst = {
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = qbe_value_decimal(QBE_BT_WORD, 0),
			};
			sv_parse_i64(stmt->expr->literal.sv, &inst.src.constant.i64);
			qbe_da_append(&block.inst, inst);
			break;
		default: return 9;
		}

		break;
	default: return 1;
	}
	stmt = stmt->next;
	switch (stmt->kind) {
	case AST_NODE_STMT_RET:
		static const struct qbe_value val[32] = {
		        [0] = qbe_value_ident_id(QBE_BT_WORD, 0),
		        [1] = qbe_value_ident_id(QBE_BT_WORD, 1),
		        [2] = qbe_value_ident_id(QBE_BT_WORD, 2),
		        [3] = qbe_value_ident_id(QBE_BT_WORD, 3),
		        [4] = qbe_value_ident_id(QBE_BT_WORD, 4),
		};
		struct qbe_inst inst_0 = {
		        .kind = QBE_INST_KIND_LOAD,
		        .dst  = val[0],
		        .src  = qbe_value_ident_sv(QBE_BT_WORD, stmt->expr->lhs->lhs->identifier.sv),
		};
		struct qbe_inst inst_1 = {
		        .kind = QBE_INST_KIND_COPY,
		        .dst  = val[1],
		        .src  = qbe_value_decimal(QBE_BT_WORD, 0),
		};
		struct qbe_inst inst_2 = {
		        .kind = QBE_INST_KIND_COPY,
		        .dst  = val[2],
		        .src  = qbe_value_decimal(QBE_BT_WORD, 0),
		};
		struct qbe_inst inst_3 = {
		        .kind = QBE_INST_KIND_ADD,
		        .dst  = val[3],
		        .lhs  = val[0],
		        .rhs  = val[1],
		};
		struct qbe_inst inst_4 = {
		        .kind = QBE_INST_KIND_MUL,
		        .dst  = val[4],
		        .lhs  = val[3],
		        .rhs  = val[2],
		};
		sv_parse_i64(stmt->expr->lhs->rhs->literal.sv, &inst_1.src.constant.i64);
		sv_parse_i64(stmt->expr->rhs->literal.sv,      &inst_2.src.constant.i64);

		qbe_da_append(&block.inst, inst_0);
		qbe_da_append(&block.inst, inst_1);
		qbe_da_append(&block.inst, inst_2);
		qbe_da_append(&block.inst, inst_3);
		qbe_da_append(&block.inst, inst_4);

		block.jmp.value = val[4];
		break;
	default: return 1;
	}

	qbe_da_append(&func.body, block);
	qbe_da_append(&module.funcs, func);

	// }}}

	// {{{ emit asm
	FILE *f = stdout;
	for (size_t i = 0; i < module.funcs.count; i++)
		qbe_emit_func(f, &module.funcs.data[i]);
	fclose(f);

	// }}}

	log_info("success");
	log_fini();

	return 0;
}
