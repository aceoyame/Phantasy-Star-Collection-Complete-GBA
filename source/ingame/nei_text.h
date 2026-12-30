/* Made by gen_text.py from nei_script.txt: change the text there. */

struct Talk {
    const char *name;
    const char *text;
};

static const struct Talk talks[19] = {
    { "PASEO",
      "Nei: This city never\nstops talking. When you\nfound me, every voice\nwas a shout.\f"
      "\020: And now?\f"
      "Nei: Now I listen for\nyours. Then the others\nare only people." },
    { "MOTA",
      "Nei: The grass is green\nbecause a machine says\nso. Somebody pressed a\nbutton for me, too.\f"
      "\020: That made you. It\ndoes not own you.\f"
      "Nei: Say that again some\nday. I want to remember\nit right." },
    { "ARIMA",
      "Nei: They blame monsters\nfor what was done here.\nIt was men.\f"
      "Nei: Nobody looks at a\nman's ears before he\nblames him.\f"
      "\020: Let them look. I\nstand next to you." },
    { "SHURE",
      "Nei: There is a smell in\nthis tower. I know it\nfrom before I had words.\f"
      "\020: We can turn back.\f"
      "Nei: No. It frightened\nme once. I want to see\nhow small it is." },
    { "OPUTA",
      "Nei: A boy asked if my\nears can hear the sea. I\nsaid yes.\f"
      "\020: Can they?\f"
      "Nei: No. But he was so\nhappy. One day I want to\nmake it true." },
    { "NIDO TOWER",
      "Nei: A father robbed a\nwhole town to get his\ngirl back. Who would do\nthat for me?\f"
      "\020: No robbing. But I\nwould come.\f"
      "Nei: Good. Then I only\nhave to wait." },
    { "ZEMA",
      "Nei: They made things by\nhand here once. So I\nmade you a cup. It\nleaks.\f"
      "\020: It is the best cup\nin the house.\f"
      "Nei: You put flowers in\nit. That is cheating." },
    { "KUERI",
      "Nei: The lake is gone.\nCan something that is\ngone come back?\f"
      "\020: Sometimes. If\nsomebody keeps its place\nfree." },
    { "PIATA",
      "Nei: I looked for myself\nin their books. I found\na number and the word\nFAILURE.\f"
      "\020: Then the book is\nnot finished.\f"
      "Nei: Give me a pen." },
    { "BIO LAB",
      "Nei: These tanks. I\nremember light through\nglass, and somebody\ncrying behind it.\f"
      "\020: Who was it?\f"
      "Nei: I think it was me.\nThere were two of us." },
    { "RORON",
      "Nei: What nobody wants\nis thrown down here. I\ndream of this place.\f"
      "Nei: You come with a\nlamp and call my name.\f"
      "\020: And you?\f"
      "Nei: I answer. Every\ntime." },
    { "UZO ISLAND",
      "Nei: A leaf of this tree\nlets you breathe under\nthe sea. Nobody planted\nit.\f"
      "\020: It wanted to live.\f"
      "Nei: Yes. I know how\nthat feels." },
    { "CLIMATROL",
      "Nei: She is up there.\nWhen she is hurt, I am\nhurt. If she stops, I\nmay stop too.\f"
      "\020: Then you will not\nface her alone.\f"
      "Nei: Promise me one\nthing. If I fall, do not\nbe silent. Call me.\f"
      "Nei: I always answer." },
    { "RUDO",
      "\002: Monsters took my\nwife and my girl. I\nswore to shoot every\none.\f"
      "Nei: I am half of one.\f"
      "\002: I know. My girl\nhad your laugh. It took\nme a while to say so." },
    { "AMY",
      "\003: Your pulse is\nfast, and your cuts\nclose overnight. No book\nexplains you.\f"
      "Nei: Is that bad?\f"
      "\003: It means I write\nmy own. If you ever get\nlost, I want to know the\nway back." },
    { "HUGH",
      "\004: Ten books I wrote\nabout animals. None says\nhow one of them felt.\nHow do you feel?\f"
      "Nei: Hungry. And happy.\f"
      "\004: Page one, then." },
    { "ANNA",
      "\005: Stay behind me in\na fight.\f"
      "Nei: I am faster than\nyou.\f"
      "\005: Then stay beside\nme. I should have said\nthat first." },
    { "KAIN",
      "\006: Folks say I only\nbreak things.\f"
      "Nei: They say I only\nfight.\f"
      "\006: Tell ya what. When\nthis is over, we two\nbuild somethin'. A boat,\nmaybe." },
    { "SHIR",
      "\007: I took a ribbon in\nPaseo. The lady had\nforty of them.\f"
      "Nei: Take it back!\f"
      "\007: I did. Then I\nbought it. Hold still,\nit goes with your hair." },
};

static const char TEXT_TOGETHER1[] =
    "Nei: I can't. Not\nagainst her. Not alone.";

static const char TEXT_TOGETHER2[] =
    "\016: Who said alone?";

static const char TEXT_TOGETHER3[] =
    "\017: We heard you, Nei.\nAll the way from Paseo.";

static const char TEXT_TOGETHER4[] =
    "\020: You are one,\nNeifirst. She is all of\nus.\f"
    "Nei: Then we end it\ntogether. And if I\nfall...\f"
    "\020: I will call you.";

static const char TEXT_LAB1[] =
    "Grandma: There you are!\nThe tank has been\nglowing since this\nmorning. Quick!";

static const char TEXT_LAB2[] =
    "Nei floats in the green\nlight. She does not\nmove.\f"
    "\020 sits down by the\nglass. He talks to her,\nas he promised.\f"
    "He tells her of the\ncity, the sea and a cup\nthat leaks. He talks all\nnight.";

static const char TEXT_LAB3[] =
    "Nei...\f"
    "It is time to get up.";

static const char TEXT_LAB4[] =
    "...You called.\f"
    "I heard all of you. It\nwas a long way, so I\nran.";

static const char TEXT_LAB5[] =
    "\020: Welcome home, Nei.\f"
    "Nei: Is there still room\nin that book? The next\npage is mine.";

static const char TEXT_LAB6[] =
    "Nei is with you again!";

static const char TEXT_LAB7[] =
    "Grandma: Her old claws\nand clothes will not do\nany more.\f"
    "Grandma: Towns far from\nhere may sell better\nones.\f"
    "Grandma: If you missed\nit, \002 has a friend in\nOputa.";

static const char TEXT_GIFT[] =
    "\002: This man and I\nhunted together, long\nago.\f"
    "Hunter: So that is her.\nGive her the necklace,\n\002. Your girl would\nlike it.\f"
    "Nei now wears a silver\nbullet on a chain.";

static const char TEXT_GIFT2[] =
    "Nei: I will take good\ncare of it.\f"
    "\002: A cat on Dezoris\nonce collected shiny\nthings. If you meet one,\ntake me along.\f"
    "\002: Wear the Magic Cap\ndown there.";

static const char TEXT_TRADE[] =
    "Cat: Shiny! You have a\nshiny on you. Swap? I\nhave a claw. Very old.\nVery bad beast.\f"
    "Nei: It was a present...\f"
    "Cat: Claw keeps you\nsafer than shiny. Cat\nknows.\f"
    "\002: Keep the memory,\nnot the metal. Take the\nclaw, Nei.\f"
    "Nei got the ANIMALCLAW.";

static const char TEXT_TRADE_RUDO[] =
    "Cat: Who gave you that\nshiny thing? Bring him\nhere. Cat has questions.";

static const char TEXT_TRADE_CAP[] =
    "Nei: Try the Magic Cap.\nThe cat might understand\nus then.";

static const char TEXT_TRADE_HINT[] =
    "Cat: I have something\nsharp. Bring me a shiny\nkeepsake.";

static const char TEXT_FULL[] =
    "Cat: Your hands are\nfull! Make room, then\nswap.";

static const char TEXT_SMALL1[] =
    "Nei: I am fine. You can\nstop looking at me like\nthat.";

static const char TEXT_SMALL2[] =
    "Nei: Everything smells\nnew. Even \020's boots.";

static const char TEXT_SMALL3[] =
    "Nei: When this is over,\nwe go to the sea. I owe\na boy the truth.";
