#include "loki.h"
#include "qbe.h"

static bool
analyze_symbol(struct ast_node *node, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	set_recurse(analyze_symbol);

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");

			struct symtab *symtab = {};
			if (symtab_find_scope_local(head->identifier.sv, &symtab)) {
				diag_error(head->identifier, "global symbol {} already declared");
				diag_note(symtab->token, "declared here");
				return *ok = false;
			}
			head->symtab = symtab_insert(head->identifier, true, head->external);
		}
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_GVAR:
		recurse(node->expr, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		symtab_reset();
		symtab_enter();
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");

			head->symtab = symtab_insert(head->identifier, false, head->external);
		}
		recurse(node->stmt, ok);
		symtab_close();
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		return *ok;
	case AST_NODE_STMT_LIST:
		symtab_enter();
		recurse(node->stmt, ok);
		symtab_close();
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
	{
		struct symtab *symtab = {};
		if (symtab_find_scope_local(node->identifier.sv, &symtab)) {
			diag_error(node->identifier, "variable {} already declared");
			diag_note(symtab->token, "duplicated declaration is here");
			goto fail;
		} else {
			node->symtab = symtab_insert(node->identifier, false, node->external);
		}
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	}
	case AST_NODE_STMT_EXPR:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_IF:
	{
		recurse(node->expr_cond, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	}
	case AST_NODE_STMT_LOOP:
	{
		recurse(node->expr_cond, ok);
		recurse(node->expr_updt, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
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
	case AST_NODE_EXPR_CALL:
		if (!symtab_find_scope_full(node->identifier.sv, &node->symtab)) {
			diag_error(node->identifier, "function {} not declared");
			goto fail;
		}
		for (struct ast_node *head = node->expr; head; head = head->next)
			recurse(head, ok);
		return *ok;
	case AST_NODE_EXPR_UN_PRE_NEG:
	case AST_NODE_EXPR_UN_PRE_INC:
	case AST_NODE_EXPR_UN_PRE_DEC:
	case AST_NODE_EXPR_UN_POST_INC:
	case AST_NODE_EXPR_UN_POST_DEC:
		return recurse(node->expr, ok);

	case AST_NODE_EXPR_BIN_ASS:
	case AST_NODE_EXPR_BIN_COMP_ADD:
	case AST_NODE_EXPR_BIN_COMP_SUB:
	case AST_NODE_EXPR_BIN_COMP_MUL:
	case AST_NODE_EXPR_BIN_COMP_SDIV:
	case AST_NODE_EXPR_BIN_COMP_UDIV:
	case AST_NODE_EXPR_BIN_COMP_SMOD:
	case AST_NODE_EXPR_BIN_COMP_UMOD:
	case AST_NODE_EXPR_BIN_COMP_BAND:
	case AST_NODE_EXPR_BIN_COMP_BOR:
	case AST_NODE_EXPR_BIN_COMP_BXOR:
	case AST_NODE_EXPR_BIN_COMP_XLSHIFT:
	case AST_NODE_EXPR_BIN_COMP_SRSHIFT:
	case AST_NODE_EXPR_BIN_COMP_URSHIFT:
	case AST_NODE_EXPR_BIN_ADD:
	case AST_NODE_EXPR_BIN_SUB:
	case AST_NODE_EXPR_BIN_MUL:
	case AST_NODE_EXPR_BIN_SDIV:
	case AST_NODE_EXPR_BIN_UDIV:
	case AST_NODE_EXPR_BIN_SMOD:
	case AST_NODE_EXPR_BIN_UMOD:
	case AST_NODE_EXPR_BIN_BAND:
	case AST_NODE_EXPR_BIN_BOR:
	case AST_NODE_EXPR_BIN_BXOR:
	case AST_NODE_EXPR_BIN_LAND:
	case AST_NODE_EXPR_BIN_LOR:
	case AST_NODE_EXPR_BIN_EQ:
	case AST_NODE_EXPR_BIN_NE:
	case AST_NODE_EXPR_BIN_SLE:
	case AST_NODE_EXPR_BIN_SLT:
	case AST_NODE_EXPR_BIN_SGE:
	case AST_NODE_EXPR_BIN_SGT:
	case AST_NODE_EXPR_BIN_ULE:
	case AST_NODE_EXPR_BIN_ULT:
	case AST_NODE_EXPR_BIN_UGE:
	case AST_NODE_EXPR_BIN_UGT:
	case AST_NODE_EXPR_BIN_XLSHIFT:
	case AST_NODE_EXPR_BIN_SRSHIFT:
	case AST_NODE_EXPR_BIN_URSHIFT:
	case AST_NODE_EXPR_BIN_SEQ:
		recurse(node->lhs, ok);
		recurse(node->rhs, ok);
		return *ok;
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
analyze_loop(struct ast_node *node, struct ast_node *ctx, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	set_recurse(analyze_loop);

	static i32 g_loop_cnt;

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		g_loop_cnt = 0;
		recurse(node->stmt, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		return *ok;
	case AST_NODE_STMT_LIST:
		recurse(node->stmt, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		if (nullptr == ctx) {
			struct token token = {};
			lex(&node->lex_begin, &token);
			diag_error(token, "cannot use break outside of loop");
			goto fail;
		} else {
			node->loop = ctx;
		}
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		if (nullptr == ctx) {
			struct token token = {};
			lex(&node->lex_begin, &token);
			diag_error(token, "cannot use continue outside of loop");
			goto fail;
		} else {
			node->loop = ctx;
		}
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_EXPR:
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_IF:
		recurse(node->t_stmt, ctx, ok);
		recurse(node->f_stmt, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_LOOP:
		node->id = ++g_loop_cnt;
		recurse(node->t_stmt, node, ok);
		recurse(node->f_stmt, node, ok);
		recurse(node->next,   ctx,  ok);
		return *ok;
	default:
		return *ok;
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
analyze_typecheck(struct ast_node *node, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	set_recurse(analyze_typecheck);

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");

			switch (head->kind) {
			default: lk_assert(false, "unreachable code");
			case AST_NODE_DECL_GVAR:
				head->symtab->type.kind = T_I32;
				break;
			case AST_NODE_DECL_FUNC:
				head->symtab->type.kind        = T_FUNC;
				head->symtab->type.param_count = 0;
				for (struct ast_node *hd = head->decl; hd; hd = hd->next)
					head->symtab->type.param_count++;
				break;
			}
		}
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_GVAR:
		recurse(node->expr, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		recurse(node->decl, ok);
		recurse(node->stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		node->symtab->type.kind = T_I32;
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_LIST:
		recurse(node->stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
		node->symtab->type.kind = T_I32;
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_EXPR:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_IF:
		recurse(node->expr_cond, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_LOOP:
		recurse(node->expr_cond, ok);
		recurse(node->expr_updt, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_EXPR_VAR:
		if (T_FUNC == node->symtab->type.kind) {
			diag_error(node->identifier, "function {} used as integer");
			goto fail;
		}
		return *ok;
	case AST_NODE_EXPR_LIT_NUM:
		return *ok;
	case AST_NODE_EXPR_CALL:
	{
		if (T_FUNC != node->symtab->type.kind) {
			diag_error(node->symtab->token, "identifier {} expected to be a function, got int");
			goto fail;
		}
		u32 param_count = 0;
		for (struct ast_node *head = node->expr; head; head = head->next)
			param_count++;
		if (param_count != node->symtab->type.param_count) {
			diag_error(
				node->identifier,
				"mismatch parameter count, expected %u, got %u",
				node->symtab->type.param_count,
				param_count
			);
			diag_note(node->symtab->token, "declared here");
			goto fail;
		}
		for (struct ast_node *head = node->expr; head; head = head->next)
			recurse(head, ok);
		return *ok;
	}
	case AST_NODE_EXPR_UN_PRE_NEG:
	case AST_NODE_EXPR_UN_PRE_INC:
	case AST_NODE_EXPR_UN_PRE_DEC:
	case AST_NODE_EXPR_UN_POST_INC:
	case AST_NODE_EXPR_UN_POST_DEC:
		recurse(node->expr, ok);
		return *ok;
	case AST_NODE_EXPR_BIN_ASS:
	case AST_NODE_EXPR_BIN_COMP_ADD:
	case AST_NODE_EXPR_BIN_COMP_SUB:
	case AST_NODE_EXPR_BIN_COMP_MUL:
	case AST_NODE_EXPR_BIN_COMP_SDIV:
	case AST_NODE_EXPR_BIN_COMP_UDIV:
	case AST_NODE_EXPR_BIN_COMP_SMOD:
	case AST_NODE_EXPR_BIN_COMP_UMOD:
	case AST_NODE_EXPR_BIN_COMP_BAND:
	case AST_NODE_EXPR_BIN_COMP_BOR:
	case AST_NODE_EXPR_BIN_COMP_BXOR:
	case AST_NODE_EXPR_BIN_COMP_XLSHIFT:
	case AST_NODE_EXPR_BIN_COMP_SRSHIFT:
	case AST_NODE_EXPR_BIN_COMP_URSHIFT:
	case AST_NODE_EXPR_BIN_ADD:
	case AST_NODE_EXPR_BIN_SUB:
	case AST_NODE_EXPR_BIN_MUL:
	case AST_NODE_EXPR_BIN_SDIV:
	case AST_NODE_EXPR_BIN_UDIV:
	case AST_NODE_EXPR_BIN_SMOD:
	case AST_NODE_EXPR_BIN_UMOD:
	case AST_NODE_EXPR_BIN_BAND:
	case AST_NODE_EXPR_BIN_BOR:
	case AST_NODE_EXPR_BIN_BXOR:
	case AST_NODE_EXPR_BIN_LAND:
	case AST_NODE_EXPR_BIN_LOR:
	case AST_NODE_EXPR_BIN_EQ:
	case AST_NODE_EXPR_BIN_NE:
	case AST_NODE_EXPR_BIN_SLE:
	case AST_NODE_EXPR_BIN_SLT:
	case AST_NODE_EXPR_BIN_SGE:
	case AST_NODE_EXPR_BIN_SGT:
	case AST_NODE_EXPR_BIN_ULE:
	case AST_NODE_EXPR_BIN_ULT:
	case AST_NODE_EXPR_BIN_UGE:
	case AST_NODE_EXPR_BIN_UGT:
	case AST_NODE_EXPR_BIN_XLSHIFT:
	case AST_NODE_EXPR_BIN_SRSHIFT:
	case AST_NODE_EXPR_BIN_URSHIFT:
	case AST_NODE_EXPR_BIN_SEQ:
		recurse(node->lhs, ok);
		recurse(node->rhs, ok);
		return *ok;
	case AST_NODE_LAST: lk_assert(false, "unreachable code");

	}

ok:
	return *ok = true;
fail:
	return *ok = false;
skip:
	return *ok;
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
	struct ast_node *ast_module = {};

	log_info("parsing");
	if (!parse_module(&lexer, &ast_module))
		return 2;
	// }}}

	// {{{ symbol check
	if (!analyze_symbol(ast_module, &(bool){true}))
		return 1;
	// }}}
	// {{{ loop check
	if (!analyze_loop(ast_module, nullptr, &(bool){true}))
		return 3;
	// }}}
	// {{{ type check
	if (!analyze_typecheck(ast_module, &(bool){true}))
		return 5;
	// }}}

	// {{{ QBE

	log_info("emiting");
	struct qbe_module module = {};

	if (!emit_qbe(ast_module, 0, &module, nullptr, &(bool){true}))
		return 4;

	// }}}

	// {{{ emit asm
	FILE *f = stdout;
	qbe_emit_module(f, &module);
	fclose(f);

	// }}}

	log_info("success");
	log_fini();

	return 0;
}
