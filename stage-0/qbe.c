#include "loki.h"
#include "qbe.h"

#include <inttypes.h>

static void
qbe_emit_sv(FILE *f, const char *prefix, struct qbe_sv sv)
{
	fprintf(f, "%s%.*s", prefix ? prefix : "", (int)sv.length, sv.s);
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
	fprintf(f, "@%.*s", (int)label.name.length, label.name.s);
	if (label.id)
		fprintf(f, ".%i", label.id);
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
	if (!identifier.global && identifier.id)
		fprintf(f, ".%"PRIu32, identifier.id);
}

extern void
qbe_emit_const(FILE *f, struct qbe_const constant)
{
	switch (constant.kind) {
	case QBE_CONST_KIND_IDENT:                  qbe_emit_ident(f,       constant.ident); break;
	case QBE_CONST_KIND_NUMBER:                 fprintf(f, "%"PRId64,   constant.i64);   break;
	case QBE_CONST_KIND_SINGLE_PRECISION_FLOAT: fprintf(f, "s_%"PRIf32, constant.f32);   break;
	case QBE_CONST_KIND_DOUBLE_PRECISION_FLOAT: fprintf(f, "d_%"PRIf64, constant.f64);   break;
	}
}

extern void
qbe_emit_value(FILE *f, struct qbe_value value)
{
	switch (value.kind) {
	case QBE_VALUE_KIND_IDENT:
		if (value.external)
			fprintf(f, "extern ");
		if (value.thread)
			fprintf(f, "thread ");
		qbe_emit_ident(f, value.ident);
		break;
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
	case QBE_INST_KIND_UDIV:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c udiv ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_REM:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c rem ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_UREM:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c urem ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_SAR:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c sar ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_SHR:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c shr ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_SHL:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c shl ", (int)inst->dst.type);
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
	case QBE_INST_KIND_BOR:
		qbe_assert(
			inst->lhs.type == inst->rhs.type && inst->dst.type == inst->rhs.type,
			"not implemented other cases yet"
		);
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c or ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_BAND:
		qbe_assert(
			inst->lhs.type == inst->rhs.type && inst->dst.type == inst->rhs.type,
			"not implemented other cases yet"
		);
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c and ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_BXOR:
		qbe_assert(
			inst->lhs.type == inst->rhs.type && inst->dst.type == inst->rhs.type,
			"not implemented other cases yet"
		);
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c xor ", (int)inst->dst.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_COPY:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c copy ", (int)inst->dst.type);
		qbe_emit_value(f, inst->src);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CEQ:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c ceq%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CNE:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c cne%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CSLE:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c csle%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CSLT:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c cslt%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CSGE:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c csge%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CSGT:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c csgt%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CULE:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c cule%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CULT:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c cult%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CUGE:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c cuge%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CUGT:
		qbe_assert(inst->lhs.type == inst->rhs.type, "not implemented other cases yet");
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c cugt%c ", QBE_BT_WORD, (int)inst->lhs.type);
		qbe_emit_value(f, inst->lhs);
		fprintf(f, ", ");
		qbe_emit_value(f, inst->rhs);
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_CALL:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c call ", (int)inst->dst.type);
		qbe_emit_value(f, inst->call.name);

		fprintf(f, "(");
		for (size_t i = 0; i < inst->call.param.count; i++) {
			if (inst->call.variadic && i == inst->call.variadic)
				fprintf(f, "... , ");

			fprintf(f, "%c ", (int)inst->call.param.data[i].type);
			qbe_emit_value(f, inst->call.param.data[i]);
			if (i + 1 < inst->call.param.count)
				fprintf(f, ", ");
		}
		fprintf(f, ")");
		fprintf(f, "\n");
		break;
	case QBE_INST_KIND_PHI:
		fprintf(f, "\t");
		qbe_emit_value(f, inst->dst);
		fprintf(f, " =%c phi ", (int)inst->dst.type);

		for (size_t i = 0; i < inst->phi.count; i++) {
			qbe_emit_label(f, inst->phi.data[i].label);
			fprintf(f, " ");
			qbe_emit_value(f, inst->phi.data[i].value);
			if (i + 1 < inst->phi.count)
				fprintf(f, ", ");
		}

		fprintf(f, "\n");
		break;
	}
}

extern void
qbe_emit_block(FILE *f, const struct qbe_block *block, struct qbe_abitype return_type)
{
	qbe_emit_label(f, block->label);
	fprintf(f, "\n");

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
qbe_emit_abitype(FILE *f, struct qbe_abitype abitype)
{
	switch (abitype.type) {
	case QBE_BT_NONE:    qbe_assert(false, "unreachable code"); break;
	case QBE_ABI_WORD:   fprintf(f, "w");  break;
	case QBE_ABI_LONG:   fprintf(f, "l");  break;
	case QBE_ABI_SINGLE: fprintf(f, "s");  break;
	case QBE_ABI_DOUBLE: fprintf(f, "d");  break;
	case QBE_ABI_UBYTE:  fprintf(f, "ub"); break;
	case QBE_ABI_UHALF:  fprintf(f, "uh"); break;
	case QBE_ABI_SBYTE:  fprintf(f, "sb"); break;
	case QBE_ABI_SHALF:  fprintf(f, "sh"); break;
	case QBE_ABI_IDENT:  qbe_emit_sv(f, ":", abitype.ident); break;
	}
}

extern void
qbe_emit_func(FILE *f, const struct qbe_function *func)
{
	qbe_emit_linkage(f, func->linkage);
	fprintf(f, "function ");
	fprintf(f, "%c ", func->return_type.type);
	qbe_emit_ident(f, func->ident);
	fprintf(f, "(");
	for (size_t i = 0; i < func->params.count; i++) {
		qbe_emit_abitype(f, func->params.data[i].arg);
		fprintf(f, " ");
		qbe_emit_sv(f, "%", func->params.data[i].ident);
		if (i + 1 < func->params.count)
			fprintf(f, ", ");
	}
	fprintf(f, ")\n");

	fprintf(f, "{\n");
	for (size_t i = 0; i < func->body.count; i++)
		qbe_emit_block(f, &func->body.data[i], func->return_type);
	fprintf(f, "}\n");
}

extern void
qbe_emit_et_type(FILE *f, enum qbe_type type)
{
	switch (type) {
	default: qbe_assert(false, "invalid type");
	case QBE_ET_WORD:   fprintf(f, "w "); break;
	case QBE_ET_LONG:   fprintf(f, "l "); break;
	case QBE_ET_SINGLE: fprintf(f, "s "); break;
	case QBE_ET_DOUBLE: fprintf(f, "d "); break;
	case QBE_ET_BYTE:   fprintf(f, "b "); break;
	case QBE_ET_HALF:   fprintf(f, "h "); break;
	}
}

extern void
qbe_emit_data_item(FILE *f, const struct qbe_data_item *data_item)
{
	switch (data_item->kind) {
	case QBE_DATA_KIND_IDENT:
		qbe_emit_ident(f, data_item->ident);
		if (data_item->offset)
			fprintf(f, " + %"PRId32, data_item->offset);
		break;
	case QBE_DATA_KIND_STR:
		fprintf(f, "\"");
		qbe_emit_sv(f, "", data_item->string);
		fprintf(f, "\"");
		break;
	case QBE_DATA_KIND_CONST:
		qbe_emit_et_type(f, data_item->type);
		qbe_emit_const(f,   data_item->constant);
		break;
	case QBE_DATA_KIND_SIZE:
		fprintf(f, "z %"PRId32, data_item->raw_size);
		break;
	}
}

extern void
qbe_emit_data(FILE *f, const struct qbe_data *data)
{
	qbe_emit_linkage(f, data->linkage);
	fprintf(f, "data ");
	qbe_emit_ident(f, data->ident);
	fprintf(f, " = ");
	if (data->alignment)
		fprintf(f, "align %"PRId32" ", data->alignment);
	fprintf(f, "{ ");
	for (size_t i = 0; i < data->count; i++) {
		qbe_emit_data_item(f, &data->data[i]);
		fprintf(f, ", ");
	}
	fprintf(f, "}\n");
}

extern void
qbe_emit_module(FILE *f, const struct qbe_module *module)
{
	for (size_t i = 0; i < module->data.count; i++) {
		qbe_emit_data(f, &module->data.data[i]);
		if (i + 1 < module->data.count)
			fprintf(f, "\n");
	}

	for (size_t i = 0; i < module->funcs.count; i++) {
		qbe_emit_func(f, &module->funcs.data[i]);
		if (i + 1 < module->funcs.count)
			fprintf(f, "\n");
	}
}
