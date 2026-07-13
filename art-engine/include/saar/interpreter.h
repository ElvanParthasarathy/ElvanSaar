/*
 * SAAR — Dalvik Bytecode Interpreter API
 *
 * Executes DEX bytecode instruction-by-instruction.
 * Supports ~60 core Dalvik opcodes needed for WhatsApp.
 */

#ifndef SAAR_INTERPRETER_H
#define SAAR_INTERPRETER_H

#include "object_model.h"

#ifdef _WIN32
    #ifdef SAAR_ART_ENGINE
        #define ART_API
    #else
        #define ART_API
    #endif
#else
    #define ART_API
#endif

/* ──────────────────────────────────────────────
 * Dalvik Opcodes (subset needed for WhatsApp)
 * ────────────────────────────────────────────── */

#define OP_NOP                  0x00
#define OP_MOVE                 0x01
#define OP_MOVE_FROM16          0x02
#define OP_MOVE_WIDE            0x04
#define OP_MOVE_OBJECT          0x07
#define OP_MOVE_RESULT          0x0A
#define OP_MOVE_RESULT_WIDE     0x0B
#define OP_MOVE_RESULT_OBJECT   0x0C
#define OP_MOVE_EXCEPTION       0x0D
#define OP_RETURN_VOID          0x0E
#define OP_RETURN               0x0F
#define OP_RETURN_WIDE          0x10
#define OP_RETURN_OBJECT        0x11
#define OP_CONST_4              0x12
#define OP_CONST_16             0x13
#define OP_CONST                0x14
#define OP_CONST_HIGH16         0x15
#define OP_CONST_WIDE_16        0x16
#define OP_CONST_WIDE_32        0x17
#define OP_CONST_WIDE           0x18
#define OP_CONST_STRING         0x1A
#define OP_CONST_CLASS          0x1C
#define OP_CHECK_CAST           0x1F
#define OP_INSTANCE_OF          0x20
#define OP_ARRAY_LENGTH         0x21
#define OP_NEW_INSTANCE         0x22
#define OP_NEW_ARRAY            0x23
#define OP_FILLED_NEW_ARRAY     0x24
#define OP_THROW                0x27
#define OP_GOTO                 0x28
#define OP_GOTO_16              0x29
#define OP_GOTO_32              0x2A
#define OP_PACKED_SWITCH        0x2B
#define OP_IF_EQ                0x32
#define OP_IF_NE                0x33
#define OP_IF_LT                0x34
#define OP_IF_GE                0x35
#define OP_IF_GT                0x36
#define OP_IF_LE                0x37
#define OP_IF_EQZ               0x38
#define OP_IF_NEZ               0x39
#define OP_IF_LTZ               0x3A
#define OP_IF_GEZ               0x3B
#define OP_IF_GTZ               0x3C
#define OP_IF_LEZ               0x3D
#define OP_AGET                 0x44
#define OP_AGET_WIDE            0x45
#define OP_AGET_OBJECT          0x46
#define OP_AGET_BYTE            0x48
#define OP_APUT                 0x4B
#define OP_APUT_WIDE            0x4C
#define OP_APUT_OBJECT          0x4D
#define OP_APUT_BYTE            0x4F
#define OP_IGET                 0x52
#define OP_IGET_WIDE            0x53
#define OP_IGET_OBJECT          0x54
#define OP_IGET_BOOLEAN         0x55
#define OP_IGET_BYTE            0x56
#define OP_IPUT                 0x59
#define OP_IPUT_WIDE            0x5A
#define OP_IPUT_OBJECT          0x5B
#define OP_IPUT_BOOLEAN         0x5C
#define OP_SGET                 0x60
#define OP_SGET_WIDE            0x61
#define OP_SGET_OBJECT          0x62
#define OP_SGET_BOOLEAN         0x63
#define OP_SPUT                 0x67
#define OP_SPUT_WIDE            0x68
#define OP_SPUT_OBJECT          0x69
#define OP_SPUT_BOOLEAN         0x6A
#define OP_INVOKE_VIRTUAL       0x6E
#define OP_INVOKE_SUPER         0x6F
#define OP_INVOKE_DIRECT        0x70
#define OP_INVOKE_STATIC        0x71
#define OP_INVOKE_INTERFACE     0x72
#define OP_INVOKE_VIRTUAL_RANGE 0x74
#define OP_INVOKE_SUPER_RANGE   0x75
#define OP_INVOKE_DIRECT_RANGE  0x76
#define OP_INVOKE_STATIC_RANGE  0x77
#define OP_NEG_INT              0x7B
#define OP_NOT_INT              0x7C
#define OP_INT_TO_LONG          0x81
#define OP_INT_TO_FLOAT         0x82
#define OP_INT_TO_DOUBLE        0x83
#define OP_LONG_TO_INT          0x84
#define OP_FLOAT_TO_INT         0x87
#define OP_DOUBLE_TO_INT        0x8A
#define OP_INT_TO_BYTE          0x8D
#define OP_INT_TO_CHAR          0x8E
#define OP_INT_TO_SHORT         0x8F
#define OP_ADD_INT              0x90
#define OP_SUB_INT              0x91
#define OP_MUL_INT              0x92
#define OP_DIV_INT              0x93
#define OP_REM_INT              0x94
#define OP_AND_INT              0x95
#define OP_OR_INT               0x96
#define OP_XOR_INT              0x97
#define OP_SHL_INT              0x98
#define OP_SHR_INT              0x99
#define OP_USHR_INT             0x9A
#define OP_ADD_LONG             0x9B
#define OP_SUB_LONG             0x9C
#define OP_MUL_LONG             0x9D
#define OP_DIV_LONG             0x9E
#define OP_ADD_INT_2ADDR        0xB0
#define OP_SUB_INT_2ADDR        0xB1
#define OP_MUL_INT_2ADDR        0xB2
#define OP_DIV_INT_2ADDR        0xB3
#define OP_REM_INT_2ADDR        0xB4
#define OP_AND_INT_2ADDR        0xB5
#define OP_OR_INT_2ADDR         0xB6
#define OP_XOR_INT_2ADDR        0xB7
#define OP_ADD_INT_LIT16        0xD0
#define OP_ADD_INT_LIT8         0xD8
#define OP_CMP_LONG             0x31

/* ──────────────────────────────────────────────
 * Stack Frame
 * ────────────────────────────────────────────── */

#define MAX_FRAME_REGISTERS 256

typedef struct saar_frame {
    /* Method being executed */
    const saar_method_t*    method;
    const dex_file_t*       dex;
    
    /* Bytecode state */
    const uint16_t*         insns;          /* Instruction pointer */
    uint32_t                insns_size;     /* Total instructions */
    uint32_t                pc;             /* Program counter (in 16-bit units) */
    
    /* Register file */
    saar_jvalue_t           regs[MAX_FRAME_REGISTERS];
    uint16_t                num_registers;
    
    /* Return value from called method */
    saar_jvalue_t           result;
    int                     has_result;
    
    /* Exception state */
    saar_object_t*          pending_exception;
    
    /* Call stack linkage */
    struct saar_frame*      caller;
} saar_frame_t;

/* ──────────────────────────────────────────────
 * Interpreter Thread State
 * ────────────────────────────────────────────── */

#define MAX_CALL_DEPTH 256

typedef struct saar_thread {
    saar_frame_t*   current_frame;
    int             call_depth;
    saar_object_t*  exception;      /* Uncaught exception */
    void*           jni_env;        /* JNI environment */
} saar_thread_t;

/* ──────────────────────────────────────────────
 * Interpreter API
 * ────────────────────────────────────────────── */

/* Initialize the interpreter */
ART_API int saar_interp_init(void);

/* Execute a method with the given arguments */
ART_API saar_jvalue_t saar_interp_execute(
    saar_thread_t*      thread,
    const saar_method_t* method,
    saar_jvalue_t*      args,
    int                 arg_count
);

/* Execute one bytecode instruction (for debugging) */
ART_API int saar_interp_step(saar_thread_t* thread, saar_frame_t* frame);

/* Create a new thread state */
ART_API saar_thread_t* saar_thread_create(void);
ART_API void saar_thread_destroy(saar_thread_t* thread);

#endif /* SAAR_INTERPRETER_H */
