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

	// {{{ symbol check

	// $main() {
	symtab_enter();
	{
		struct ast_node *stmt;
		stmt = &ast_func->stmt[0];

		lk_assert(AST_NODE_STMT_DECL_VAR == stmt->kind, "expected AST_NODE_STMT_DECL_VAR");

		bool found = symtab_find_scope_local(stmt->identifier.sv, &(struct symtab *){});


		if (found) {
			diag_error(
				stmt->identifier,
				"variable %.*s already declared",
				stmt->identifier.sv.length, stmt->identifier.sv.s
			);
			return 11;
		} else {
			struct symtab *symtab = stmt->symtab = symtab_alloc();
			symtab->parent   = g_symtab_parent;
			symtab->symbol   = stmt->identifier.sv;
			symtab->token    = stmt->identifier;
			symtab->prev     = g_symtab_current;
			symtab->id       = g_symtab_entries_cnt;
			g_symtab_current = symtab;
		}
		stmt = stmt->next;

		found = symtab_find_scope_full(stmt->expr->lhs->lhs->identifier.sv, &stmt->expr->lhs->lhs->symtab);

		if (!found) {
			diag_error(
				stmt->expr->lhs->lhs->identifier,
				"variable %.*s not declared",
				stmt->expr->lhs->lhs->identifier.sv.length, stmt->expr->lhs->lhs->identifier.sv.s
			);
			return 12;
		}

	}
	symtab_close();
	// }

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
		const struct symtab *symtab = stmt->symtab;
		struct qbe_value dst = qbe_value_ident_sv(QBE_BT_LONG, symtab->symbol, .ident.id = symtab->id);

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
		struct symtab *symtab = stmt->expr->lhs->lhs->symtab;
		struct qbe_inst inst_0 = {
		        .kind = QBE_INST_KIND_LOAD,
		        .dst  = val[0],
			.src  = qbe_value_ident_sv(QBE_BT_WORD, symtab->symbol, .ident.id = symtab->id),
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
