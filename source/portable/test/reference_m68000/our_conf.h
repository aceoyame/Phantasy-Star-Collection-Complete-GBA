/* our_conf.h - what the comparison needs from Musashi: only the 68000, nothing special.  (Everything else in this folder is
 * Musashi 4.10 as Karl Stenerud wrote it, github.com/kstenerud/Musashi; licence in readme.txt.) */
#ifndef M68KCONF__HEADER
#define M68KCONF__HEADER
#define OPT_OFF             0
#define OPT_ON              1
#define OPT_SPECIFY_HANDLER 2
#define M68K_COMPILE_FOR_MAME      OPT_OFF
#define M68K_EMULATE_010           OPT_OFF
#define M68K_EMULATE_EC020         OPT_OFF
#define M68K_EMULATE_020           OPT_OFF
#define M68K_EMULATE_030           OPT_OFF
#define M68K_EMULATE_040           OPT_OFF
#define M68K_SEPARATE_READS        OPT_OFF
#define M68K_SIMULATE_PD_WRITES    OPT_OFF
#define M68K_EMULATE_INT_ACK       OPT_SPECIFY_HANDLER
#define M68K_INT_ACK_CALLBACK(A)   reference_interrupt_begins(A)
int reference_interrupt_begins(int level);
#define M68K_EMULATE_BKPT_ACK      OPT_OFF
#define M68K_BKPT_ACK_CALLBACK()
#define M68K_EMULATE_TRACE         OPT_OFF
#define M68K_EMULATE_RESET         OPT_OFF
#define M68K_RESET_CALLBACK()
#define M68K_CMPILD_HAS_CALLBACK   OPT_OFF
#define M68K_CMPILD_CALLBACK(v, r)
#define M68K_RTE_HAS_CALLBACK      OPT_OFF
#define M68K_RTE_CALLBACK()
#define M68K_TAS_HAS_CALLBACK      OPT_OFF
#define M68K_TAS_CALLBACK()        0
#define M68K_ILLG_HAS_CALLBACK     OPT_OFF
#define M68K_ILLG_CALLBACK(opcode) 0
#define M68K_EMULATE_FC            OPT_OFF
#define M68K_SET_FC_CALLBACK(A)
#define M68K_MONITOR_PC            OPT_OFF
#define M68K_SET_PC_CALLBACK(A)
#define M68K_INSTRUCTION_HOOK      OPT_OFF
#define M68K_INSTRUCTION_CALLBACK(pc)
#define M68K_EMULATE_PREFETCH      OPT_OFF
#define M68K_EMULATE_ADDRESS_ERROR OPT_OFF
#define M68K_ALINE_HOOK            OPT_OFF
#define M68K_ALINE_CALLBACK()
#define M68K_LOG_ENABLE            OPT_OFF
#define M68K_LOG_1010_1111         OPT_OFF
#define M68K_LOG_FILEHANDLE        some_file_handle
#define M68K_EMULATE_PMMU          OPT_OFF
#define M68K_USE_64_BIT            OPT_ON
#endif
