#include "loki.h"
#include "lex.h"
#include "qbe.h"

#include <stdio.h>
#include <inttypes.h>

static bool
analyze_symbol(struct ast_node *node, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_DECL_FUNC:
		symtab_enter();
		for (struct ast_node **stmt_head = &node->stmt; *stmt_head; stmt_head = &(*stmt_head)->next) {
			if (analyze_symbol(*stmt_head, ok))
				continue;

			goto fail;
		}
		symtab_close();
		goto ok;
	case AST_NODE_STMT_RET:
		return analyze_symbol(node->expr, ok);
	case AST_NODE_STMT_DECL_VAR:
		{
			struct symtab *symtab = {};
			if (symtab_find_scope_local(node->identifier.sv, &symtab)) {
				diag_error(node->identifier, "variable {} already declared");
				diag_note(symtab->token, "duplicated declaration is here");
				goto fail;
			} else {
				node->symtab = symtab_insert(node->identifier);
			}
			return *ok = true;
		}
	case AST_NODE_EXPR_VAR:
		{
			if (!symtab_find_scope_full(node->identifier.sv, &node->symtab)) {
				diag_error(node->identifier, "variable {} not declared");
				goto fail;
			}
			goto ok;
		}
	case AST_NODE_EXPR_LIT_NUM:
		goto ok;
	case AST_NODE_EXPR_UN_NEG:
		return analyze_symbol(node->expr, ok);

	case AST_NODE_EXPR_BIN_ADD:
	case AST_NODE_EXPR_BIN_SUB:
	case AST_NODE_EXPR_BIN_MUL:
	case AST_NODE_EXPR_BIN_DIV:
		analyze_symbol(node->lhs, ok);
		return analyze_symbol(node->rhs, ok);
	case AST_NODE_LAST: lk_assert(false, "unreachable code");
	}
	lk_unreachable();
ok:
	return *ok = true;
fail:
	return *ok = false;
skip:
	return *ok;
}

static bool
ast_emit_qbe(struct ast_node *node, struct qbe_function *func, bool *ok)
{

	lk_assert(AST_NODE_DECL_FUNC == node->kind, "only function for now");

	*func = (struct qbe_function){
		.linkage.export   = true,
		.ident            = node->identifier.sv,
		.return_type.type = QBE_ABI_WORD,
	};


	return false;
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
	if (!analyze_symbol(ast_func, &(bool){true}))
		return 1;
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
