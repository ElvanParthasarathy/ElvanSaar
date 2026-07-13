/*
 * SAAR — Dalvik Bytecode Interpreter
 *
 * Switch-based interpreter executing one instruction at a time.
 * Handles register-based operations, method calls (virtual/static/direct),
 * field access, arithmetic, branching, exceptions, and object creation.
 */

#include "saar/interpreter.h"
#include "saar/class_loader.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Forward declaration */
extern saar_class_loader_t* g_class_loader;

/* ──────────────────────────────────────────────
 * Instruction Decoding Helpers
 * ────────────────────────────────────────────── */

/* Most Dalvik instructions are 1-3 16-bit code units */
#define INST_AA(inst)   (uint8_t)((inst) >> 8)
#define INST_A(inst)    (uint8_t)(((inst) >> 8) & 0x0F)
#define INST_B(inst)    (uint8_t)(((inst) >> 12) & 0x0F)

/* Fetch signed branch offset */
#define FETCH_s2(insns, pc)  ((int16_t)(insns)[(pc) + 1])
#define FETCH_u2(insns, pc)  ((uint16_t)(insns)[(pc) + 1])
#define FETCH_u4(insns, pc)  ((uint32_t)(insns)[(pc) + 1] | ((uint32_t)(insns)[(pc) + 2] << 16))
#define FETCH_s4(insns, pc)  ((int32_t)FETCH_u4(insns, pc))

/* ──────────────────────────────────────────────
 * Thread Management
 * ────────────────────────────────────────────── */

ART_API int saar_interp_init(void) {
    printf("[SAAR-ART] Interpreter initialized.\n");
    return 0;
}

ART_API saar_thread_t* saar_thread_create(void) {
    saar_thread_t* thread = (saar_thread_t*)calloc(1, sizeof(saar_thread_t));
    return thread;
}

ART_API void saar_thread_destroy(saar_thread_t* thread) {
    free(thread);
}

/* ──────────────────────────────────────────────
 * Frame Setup
 * ────────────────────────────────────────────── */

static saar_frame_t* frame_push(saar_thread_t* thread, const saar_method_t* method) {
    if (thread->call_depth >= MAX_CALL_DEPTH) {
        fprintf(stderr, "[SAAR-ART] Stack overflow! Depth=%d\n", thread->call_depth);
        return NULL;
    }
    
    saar_frame_t* frame = (saar_frame_t*)calloc(1, sizeof(saar_frame_t));
    if (!frame) return NULL;
    
    frame->method = method;
    frame->dex = method->dex;
    frame->caller = thread->current_frame;
    
    if (method->type == METHOD_BYTECODE && method->code) {
        frame->insns = dex_get_insns(method->code);
        frame->insns_size = method->code->insns_size;
        frame->num_registers = method->code->registers_size;
    }
    
    thread->current_frame = frame;
    thread->call_depth++;
    return frame;
}

static void frame_pop(saar_thread_t* thread) {
    saar_frame_t* frame = thread->current_frame;
    if (!frame) return;
    
    thread->current_frame = frame->caller;
    thread->call_depth--;
    free(frame);
}

/* ──────────────────────────────────────────────
 * Single Instruction Execution
 * ────────────────────────────────────────────── */

ART_API int saar_interp_step(saar_thread_t* thread, saar_frame_t* frame) {
    if (!frame || !frame->insns || frame->pc >= frame->insns_size) {
        return -1; /* End of method */
    }
    
    uint16_t inst = frame->insns[frame->pc];
    uint8_t opcode = inst & 0xFF;
    saar_jvalue_t* regs = frame->regs;
    
    switch (opcode) {
        /* ──── NOP ──── */
        case OP_NOP:
            frame->pc++;
            break;
            
        /* ──── MOVE ──── */
        case OP_MOVE:
        case OP_MOVE_OBJECT:
            regs[INST_A(inst)] = regs[INST_B(inst)];
            frame->pc++;
            break;
            
        case OP_MOVE_FROM16:
            regs[INST_AA(inst)] = regs[FETCH_u2(frame->insns, frame->pc)];
            frame->pc += 2;
            break;
            
        case OP_MOVE_WIDE:
            regs[INST_A(inst)].j = regs[INST_B(inst)].j;
            frame->pc++;
            break;
            
        case OP_MOVE_RESULT:
        case OP_MOVE_RESULT_OBJECT:
            regs[INST_AA(inst)] = frame->result;
            frame->pc++;
            break;
            
        case OP_MOVE_RESULT_WIDE:
            regs[INST_AA(inst)].j = frame->result.j;
            frame->pc++;
            break;
            
        case OP_MOVE_EXCEPTION:
            regs[INST_AA(inst)].l = frame->pending_exception;
            frame->pending_exception = NULL;
            frame->pc++;
            break;
            
        /* ──── RETURN ──── */
        case OP_RETURN_VOID:
            frame->result.j = 0;
            return 1; /* Signal: method returned */
            
        case OP_RETURN:
            frame->result = regs[INST_AA(inst)];
            return 1;
            
        case OP_RETURN_WIDE:
            frame->result.j = regs[INST_AA(inst)].j;
            return 1;
            
        case OP_RETURN_OBJECT:
            frame->result.l = regs[INST_AA(inst)].l;
            return 1;
            
        /* ──── CONST ──── */
        case OP_CONST_4:
            regs[INST_A(inst)].i = (int32_t)((int8_t)(INST_B(inst) << 4)) >> 4;
            frame->pc++;
            break;
            
        case OP_CONST_16:
            regs[INST_AA(inst)].i = (int32_t)(int16_t)FETCH_u2(frame->insns, frame->pc);
            frame->pc += 2;
            break;
            
        case OP_CONST:
            regs[INST_AA(inst)].i = FETCH_s4(frame->insns, frame->pc);
            frame->pc += 3;
            break;
            
        case OP_CONST_HIGH16:
            regs[INST_AA(inst)].i = (int32_t)FETCH_u2(frame->insns, frame->pc) << 16;
            frame->pc += 2;
            break;
            
        case OP_CONST_WIDE_16:
            regs[INST_AA(inst)].j = (int64_t)(int16_t)FETCH_u2(frame->insns, frame->pc);
            frame->pc += 2;
            break;
            
        case OP_CONST_WIDE_32:
            regs[INST_AA(inst)].j = (int64_t)FETCH_s4(frame->insns, frame->pc);
            frame->pc += 3;
            break;
            
        case OP_CONST_STRING: {
            uint16_t string_idx = FETCH_u2(frame->insns, frame->pc);
            const char* str = dex_get_string(frame->dex, string_idx);
            regs[INST_AA(inst)].l = (saar_object_t*)saar_string_alloc(str);
            frame->pc += 2;
            break;
        }
        
        /* ──── NEW INSTANCE ──── */
        case OP_NEW_INSTANCE: {
            uint16_t type_idx = FETCH_u2(frame->insns, frame->pc);
            const char* desc = dex_get_type_descriptor(frame->dex, type_idx);
            if (g_class_loader) {
                saar_class_t* klass = saar_classloader_find(g_class_loader, desc);
                if (klass) {
                    regs[INST_AA(inst)].l = saar_object_alloc(klass);
                } else {
                    fprintf(stderr, "[SAAR-ART] Class not found: %s\n", desc);
                    regs[INST_AA(inst)].l = NULL;
                }
            }
            frame->pc += 2;
            break;
        }
        
        /* ──── ARRAY ──── */
        case OP_ARRAY_LENGTH:
            if (regs[INST_B(inst)].l) {
                saar_array_t* arr = (saar_array_t*)regs[INST_B(inst)].l;
                regs[INST_A(inst)].i = arr->length;
            } else {
                /* NullPointerException */
                regs[INST_A(inst)].i = 0;
            }
            frame->pc++;
            break;
            
        case OP_NEW_ARRAY: {
            int32_t length = regs[INST_B(inst)].i;
            regs[INST_A(inst)].l = (saar_object_t*)saar_array_alloc(NULL, length, sizeof(int32_t));
            frame->pc += 2;
            break;
        }
        
        /* ──── BRANCH ──── */
        case OP_GOTO:
            frame->pc += (int8_t)INST_AA(inst);
            break;
            
        case OP_GOTO_16:
            frame->pc += FETCH_s2(frame->insns, frame->pc);
            break;
            
        case OP_GOTO_32:
            frame->pc += FETCH_s4(frame->insns, frame->pc);
            break;
            
        /* ──── IF (two-register) ──── */
        case OP_IF_EQ:
            if (regs[INST_A(inst)].i == regs[INST_B(inst)].i)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_NE:
            if (regs[INST_A(inst)].i != regs[INST_B(inst)].i)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_LT:
            if (regs[INST_A(inst)].i < regs[INST_B(inst)].i)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_GE:
            if (regs[INST_A(inst)].i >= regs[INST_B(inst)].i)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_GT:
            if (regs[INST_A(inst)].i > regs[INST_B(inst)].i)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_LE:
            if (regs[INST_A(inst)].i <= regs[INST_B(inst)].i)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
            
        /* ──── IF (zero-test) ──── */
        case OP_IF_EQZ:
            if (regs[INST_AA(inst)].i == 0)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_NEZ:
            if (regs[INST_AA(inst)].i != 0)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_LTZ:
            if (regs[INST_AA(inst)].i < 0)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_GEZ:
            if (regs[INST_AA(inst)].i >= 0)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_GTZ:
            if (regs[INST_AA(inst)].i > 0)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
        case OP_IF_LEZ:
            if (regs[INST_AA(inst)].i <= 0)
                frame->pc += FETCH_s2(frame->insns, frame->pc);
            else frame->pc += 2;
            break;
            
        /* ──── INSTANCE FIELD ACCESS ──── */
        case OP_IGET:
        case OP_IGET_BOOLEAN:
        case OP_IGET_BYTE: {
            saar_object_t* obj = regs[INST_B(inst)].l;
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (obj && g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field) {
                    regs[INST_A(inst)].i = OBJ_GET_INT(obj, field->offset);
                }
            }
            frame->pc += 2;
            break;
        }
        case OP_IGET_WIDE: {
            saar_object_t* obj = regs[INST_B(inst)].l;
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (obj && g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field) {
                    regs[INST_A(inst)].j = OBJ_GET_LONG(obj, field->offset);
                }
            }
            frame->pc += 2;
            break;
        }
        case OP_IGET_OBJECT: {
            saar_object_t* obj = regs[INST_B(inst)].l;
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (obj && g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field) {
                    regs[INST_A(inst)].l = OBJ_GET_OBJ(obj, field->offset);
                }
            }
            frame->pc += 2;
            break;
        }
        case OP_IPUT:
        case OP_IPUT_BOOLEAN: {
            saar_object_t* obj = regs[INST_B(inst)].l;
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (obj && g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field) {
                    OBJ_SET_INT(obj, field->offset, regs[INST_A(inst)].i);
                }
            }
            frame->pc += 2;
            break;
        }
        case OP_IPUT_WIDE: {
            saar_object_t* obj = regs[INST_B(inst)].l;
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (obj && g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field) {
                    OBJ_SET_LONG(obj, field->offset, regs[INST_A(inst)].j);
                }
            }
            frame->pc += 2;
            break;
        }
        case OP_IPUT_OBJECT: {
            saar_object_t* obj = regs[INST_B(inst)].l;
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (obj && g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field) {
                    OBJ_SET_OBJ(obj, field->offset, regs[INST_A(inst)].l);
                }
            }
            frame->pc += 2;
            break;
        }
        
        /* ──── STATIC FIELD ACCESS ──── */
        case OP_SGET:
        case OP_SGET_BOOLEAN: {
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field && field->declaring_class && field->declaring_class->static_values) {
                    regs[INST_AA(inst)] = field->declaring_class->static_values[field->field_idx];
                }
            }
            frame->pc += 2;
            break;
        }
        case OP_SGET_OBJECT: {
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field && field->declaring_class && field->declaring_class->static_values) {
                    regs[INST_AA(inst)] = field->declaring_class->static_values[field->field_idx];
                }
            }
            frame->pc += 2;
            break;
        }
        case OP_SPUT:
        case OP_SPUT_BOOLEAN: {
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field && field->declaring_class && field->declaring_class->static_values) {
                    field->declaring_class->static_values[field->field_idx] = regs[INST_AA(inst)];
                }
            }
            frame->pc += 2;
            break;
        }
        case OP_SPUT_OBJECT: {
            uint16_t field_idx = FETCH_u2(frame->insns, frame->pc);
            if (g_class_loader) {
                saar_field_t* field = saar_resolve_field(g_class_loader, frame->dex, field_idx);
                if (field && field->declaring_class && field->declaring_class->static_values) {
                    field->declaring_class->static_values[field->field_idx] = regs[INST_AA(inst)];
                }
            }
            frame->pc += 2;
            break;
        }
        
        /* ──── INVOKE ──── */
        case OP_INVOKE_VIRTUAL:
        case OP_INVOKE_SUPER:
        case OP_INVOKE_DIRECT:
        case OP_INVOKE_STATIC:
        case OP_INVOKE_INTERFACE: {
            /* Decode: B|A|op CCCC G|F|E|D
             * A = arg count, B = method ref
             * C = method index, D-G = arg registers */
            uint8_t arg_count = INST_B(inst);
            uint16_t method_idx = FETCH_u2(frame->insns, frame->pc);
            uint16_t arg_regs = (arg_count > 0) ? frame->insns[frame->pc + 2] : 0;
            
            /* Decode argument registers */
            saar_jvalue_t call_args[5];
            uint8_t reg_d = (uint8_t)(arg_regs & 0x0F);
            uint8_t reg_e = (uint8_t)((arg_regs >> 4) & 0x0F);
            uint8_t reg_f = (uint8_t)((arg_regs >> 8) & 0x0F);
            uint8_t reg_g = (uint8_t)((arg_regs >> 12) & 0x0F);
            uint8_t reg_a = INST_A(inst);
            
            if (arg_count > 0) call_args[0] = regs[reg_d];
            if (arg_count > 1) call_args[1] = regs[reg_e];
            if (arg_count > 2) call_args[2] = regs[reg_f];
            if (arg_count > 3) call_args[3] = regs[reg_g];
            if (arg_count > 4) call_args[4] = regs[reg_a];
            
            /* Resolve and call method */
            if (g_class_loader) {
                saar_method_t* callee = saar_resolve_method(g_class_loader, frame->dex, method_idx);
                if (callee) {
                    /* Virtual dispatch */
                    if (opcode == OP_INVOKE_VIRTUAL && arg_count > 0 && call_args[0].l) {
                        saar_class_t* actual = call_args[0].l->klass;
                        if (actual && callee->vtable_index < actual->vtable_size) {
                            callee = actual->vtable[callee->vtable_index];
                        }
                    }
                    
                    saar_jvalue_t ret = saar_interp_execute(thread, callee, call_args, arg_count);
                    frame->result = ret;
                    frame->has_result = 1;
                } else {
                    const char* cls = dex_get_method_class(frame->dex, method_idx);
                    const char* name = dex_get_method_name(frame->dex, method_idx);
                    fprintf(stderr, "[SAAR-ART] Unresolved method: %s.%s\n",
                            cls ? cls : "?", name ? name : "?");
                    frame->result.j = 0;
                    frame->has_result = 1;
                }
            }
            
            frame->pc += 3;
            break;
        }
        
        /* ──── ARITHMETIC ──── */
        case OP_ADD_INT:
            regs[INST_AA(inst)].i = regs[FETCH_u2(frame->insns, frame->pc) & 0xFF].i +
                                     regs[(FETCH_u2(frame->insns, frame->pc) >> 8) & 0xFF].i;
            frame->pc += 2;
            break;
        case OP_SUB_INT:
            regs[INST_AA(inst)].i = regs[FETCH_u2(frame->insns, frame->pc) & 0xFF].i -
                                     regs[(FETCH_u2(frame->insns, frame->pc) >> 8) & 0xFF].i;
            frame->pc += 2;
            break;
        case OP_MUL_INT:
            regs[INST_AA(inst)].i = regs[FETCH_u2(frame->insns, frame->pc) & 0xFF].i *
                                     regs[(FETCH_u2(frame->insns, frame->pc) >> 8) & 0xFF].i;
            frame->pc += 2;
            break;
        case OP_DIV_INT: {
            int32_t divisor = regs[(FETCH_u2(frame->insns, frame->pc) >> 8) & 0xFF].i;
            if (divisor == 0) {
                fprintf(stderr, "[SAAR-ART] ArithmeticException: / by zero\n");
                regs[INST_AA(inst)].i = 0;
            } else {
                regs[INST_AA(inst)].i = regs[FETCH_u2(frame->insns, frame->pc) & 0xFF].i / divisor;
            }
            frame->pc += 2;
            break;
        }
        case OP_AND_INT:
            regs[INST_AA(inst)].i = regs[FETCH_u2(frame->insns, frame->pc) & 0xFF].i &
                                     regs[(FETCH_u2(frame->insns, frame->pc) >> 8) & 0xFF].i;
            frame->pc += 2;
            break;
        case OP_OR_INT:
            regs[INST_AA(inst)].i = regs[FETCH_u2(frame->insns, frame->pc) & 0xFF].i |
                                     regs[(FETCH_u2(frame->insns, frame->pc) >> 8) & 0xFF].i;
            frame->pc += 2;
            break;
        case OP_XOR_INT:
            regs[INST_AA(inst)].i = regs[FETCH_u2(frame->insns, frame->pc) & 0xFF].i ^
                                     regs[(FETCH_u2(frame->insns, frame->pc) >> 8) & 0xFF].i;
            frame->pc += 2;
            break;
            
        /* ──── 2ADDR Arithmetic ──── */
        case OP_ADD_INT_2ADDR:
            regs[INST_A(inst)].i += regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_SUB_INT_2ADDR:
            regs[INST_A(inst)].i -= regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_MUL_INT_2ADDR:
            regs[INST_A(inst)].i *= regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_DIV_INT_2ADDR: {
            int32_t d = regs[INST_B(inst)].i;
            if (d != 0) regs[INST_A(inst)].i /= d;
            frame->pc++;
            break;
        }
        case OP_AND_INT_2ADDR:
            regs[INST_A(inst)].i &= regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_OR_INT_2ADDR:
            regs[INST_A(inst)].i |= regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_XOR_INT_2ADDR:
            regs[INST_A(inst)].i ^= regs[INST_B(inst)].i;
            frame->pc++;
            break;
            
        /* ──── Literal Arithmetic ──── */
        case OP_ADD_INT_LIT16:
            regs[INST_A(inst)].i = regs[INST_B(inst)].i + FETCH_s2(frame->insns, frame->pc);
            frame->pc += 2;
            break;
        case OP_ADD_INT_LIT8:
            regs[INST_AA(inst)].i = regs[FETCH_u2(frame->insns, frame->pc) & 0xFF].i +
                                     (int8_t)(FETCH_u2(frame->insns, frame->pc) >> 8);
            frame->pc += 2;
            break;
            
        /* ──── Type Conversion ──── */
        case OP_INT_TO_LONG:
            regs[INST_A(inst)].j = (int64_t)regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_INT_TO_FLOAT:
            regs[INST_A(inst)].f = (float)regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_INT_TO_DOUBLE:
            regs[INST_A(inst)].d = (double)regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_LONG_TO_INT:
            regs[INST_A(inst)].i = (int32_t)regs[INST_B(inst)].j;
            frame->pc++;
            break;
        case OP_INT_TO_BYTE:
            regs[INST_A(inst)].i = (int8_t)regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_INT_TO_CHAR:
            regs[INST_A(inst)].i = (uint16_t)regs[INST_B(inst)].i;
            frame->pc++;
            break;
        case OP_INT_TO_SHORT:
            regs[INST_A(inst)].i = (int16_t)regs[INST_B(inst)].i;
            frame->pc++;
            break;
            
        /* ──── COMPARE ──── */
        case OP_CMP_LONG: {
            int64_t a = regs[INST_B(inst)].j;
            int64_t b = regs[FETCH_u2(frame->insns, frame->pc) & 0xFF].j;
            regs[INST_A(inst)].i = (a > b) ? 1 : ((a < b) ? -1 : 0);
            frame->pc += 2;
            break;
        }
        
        /* ──── CHECK CAST / INSTANCEOF ──── */
        case OP_CHECK_CAST:
            /* For now, just skip (no type checking in v1) */
            frame->pc += 2;
            break;
            
        case OP_INSTANCE_OF: {
            uint16_t type_idx = FETCH_u2(frame->insns, frame->pc);
            saar_object_t* obj = regs[INST_B(inst)].l;
            if (obj && g_class_loader) {
                const char* desc = dex_get_type_descriptor(frame->dex, type_idx);
                saar_class_t* klass = saar_classloader_find(g_class_loader, desc);
                regs[INST_A(inst)].i = saar_instanceof(obj, klass) ? 1 : 0;
            } else {
                regs[INST_A(inst)].i = 0;
            }
            frame->pc += 2;
            break;
        }
        
        /* ──── THROW ──── */
        case OP_THROW:
            frame->pending_exception = regs[INST_AA(inst)].l;
            return -2; /* Exception thrown */
            
        default:
            fprintf(stderr, "[SAAR-ART] Unhandled opcode: 0x%02X at pc=%u in %s.%s\n",
                    opcode, frame->pc,
                    frame->method->class_descriptor ? frame->method->class_descriptor : "?",
                    frame->method->name ? frame->method->name : "?");
            frame->pc++;
            break;
    }
    
    return 0; /* Continue execution */
}

/* ──────────────────────────────────────────────
 * Full Method Execution
 * ────────────────────────────────────────────── */

ART_API saar_jvalue_t saar_interp_execute(
    saar_thread_t*       thread,
    const saar_method_t* method,
    saar_jvalue_t*       args,
    int                  arg_count) {
    
    saar_jvalue_t result;
    memset(&result, 0, sizeof(result));
    
    if (!thread || !method) return result;
    
    /* Handle native methods */
    if (method->type == METHOD_NATIVE && method->native_impl) {
        saar_object_t* this_obj = (arg_count > 0) ? args[0].l : NULL;
        result = method->native_impl(thread->jni_env, this_obj,
                                      arg_count > 1 ? args + 1 : NULL,
                                      arg_count > 1 ? arg_count - 1 : 0);
        return result;
    }
    
    /* Handle internal methods */
    if (method->type == METHOD_INTERNAL && method->native_impl) {
        result = method->native_impl(thread->jni_env, NULL, args, arg_count);
        return result;
    }
    
    /* Bytecode execution */
    if (method->type != METHOD_BYTECODE || !method->code) {
        fprintf(stderr, "[SAAR-ART] No code for method %s.%s\n",
                method->class_descriptor ? method->class_descriptor : "?",
                method->name ? method->name : "?");
        return result;
    }
    
    saar_frame_t* frame = frame_push(thread, method);
    if (!frame) return result;
    
    /* Set up arguments in registers */
    /* Dalvik puts args in the LAST registers: v(num_regs - num_args) ... v(num_regs - 1) */
    int first_arg_reg = frame->num_registers - method->code->ins_size;
    for (int i = 0; i < arg_count && i < method->code->ins_size; i++) {
        frame->regs[first_arg_reg + i] = args[i];
    }
    
    /* Execute instructions */
    int max_steps = 1000000; /* Safety limit */
    while (max_steps-- > 0) {
        int ret = saar_interp_step(thread, frame);
        if (ret != 0) {
            result = frame->result;
            break;
        }
    }
    
    if (max_steps <= 0) {
        fprintf(stderr, "[SAAR-ART] Execution limit reached in %s.%s\n",
                method->class_descriptor ? method->class_descriptor : "?",
                method->name ? method->name : "?");
    }
    
    frame_pop(thread);
    return result;
}
