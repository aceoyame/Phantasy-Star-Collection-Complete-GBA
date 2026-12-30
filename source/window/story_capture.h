/* This temporary state lasts only for the synchronous map capture. */
#define STORY_IS_OPEN (*(volatile u8 *)0x02028F6F)
enum { CAPTURING_MAP = 0xA5 };
