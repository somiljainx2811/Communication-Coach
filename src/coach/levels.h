// levels.h - what each level of each language actually means.
//
// Until now a level was one phrase in the prompt ("about B1"), so the
// model had nothing concrete to change. A LevelProfile pins down, per
// language and per level: what the learner can do, roughly how many
// words they know, the grammar they have met (and the grammar this
// level introduces), how long sentences may be, what to avoid, how
// much English to use, and a sample sentence at exactly that level.
//
// The vocabulary figures are the commonly quoted approximate sizes for
// each scale (CEFR estimates, JLPT and HSK word lists); they are a
// guide for the tutor, not a measurement of the learner.

#ifndef COACH_COACH_LEVELS_H
#define COACH_COACH_LEVELS_H

#include <string>
#include <vector>

#include "coach/languages.h"

namespace coach::coach {

struct LevelPhrase {
    const char* text;
    const char* reading;  // "" when the language needs none
    const char* meaning;  // "" for English
};

struct LevelProfile {
    std::string label;    // "B1", "N4", "HSK 3", "Starter"
    std::string title;    // "Intermediate"
    std::string can_do;
    std::string vocab;    // approximate vocabulary size
    std::string sentence; // sentence length / complexity limit
    std::string avoid;
    std::vector<const char*> new_grammar;  // introduced at this level
    std::string known_grammar;             // everything up to and including this level
    LevelPhrase example{"", "", ""};
    int english_pct = 100;     // how much of the explanation is in English
    int suggestions = 3;       // suggested replies to offer (0 = none)
    bool show_reading = false; // readings visible by default
    bool reveal_meaning = false;  // translations hidden until tapped
    int rank = 0;              // 0 Starter .. 6 C2 (CEFR-equivalent)
};

namespace detail {

struct RankText {
    const char* title;
    const char* can_do;
    const char* sentence;
    const char* avoid;
    int english_pct;
    int suggestions;
};

inline const RankText& Rank(int r) {
    static const RankText k[7] = {
        {"Absolute beginner",
         "knows nothing yet. Needs the sounds, the writing system and a handful of survival phrases they can say "
         "straight away.",
         "1 to 4 words per phrase, one idea at a time, always with the English meaning.",
         "sentences longer than 4 words, any tense but the present, and grammar terms without a plain-English "
         "explanation.",
         100, 3},
        {"Beginner",
         "can understand and use familiar everyday expressions and very basic phrases; can introduce themselves and "
         "ask and answer simple personal questions.",
         "3 to 7 words, present tense, one clause.",
         "past and future tenses unless the lesson teaches them, subordinate clauses, idioms and rare words.",
         90, 3},
        {"Elementary",
         "can handle simple routine exchanges on familiar topics and describe their background and surroundings in "
         "simple terms.",
         "5 to 10 words, simple past and future allowed, at most two clauses joined by and, but or because.",
         "subjunctive or conditional moods beyond the basics, passive voice, idioms, literary words.",
         75, 2},
        {"Intermediate",
         "can cope with most situations while travelling, write simple connected text, and describe experiences, "
         "plans and opinions.",
         "8 to 15 words, connected sentences, relative clauses and conditionals allowed.",
         "very rare words, long chains of subordinate clauses and specialist jargon.",
         50, 1},
        {"Upper-intermediate",
         "can interact fluently with native speakers, write clear detailed text and explain a viewpoint with "
         "arguments for and against.",
         "12 to 22 words, complex sentences, passive voice, reported speech and common idioms.",
         "obscure literary forms and heavy slang unless the learner asks.",
         25, 0},
        {"Advanced",
         "can express ideas fluently and flexibly for social, academic and professional purposes and understand "
         "demanding, longer texts.",
         "natural native-like length and rhythm, with nuance, implication and collocations.",
         "over-explaining; keep it natural.",
         10, 0},
        {"Mastery",
         "can express themselves precisely, differentiating fine shades of meaning even in complex situations.",
         "unrestricted: literary, technical and rare registers, with subtle stylistic choices.",
         "nothing, but explain only what is genuinely subtle.",
         0, 0},
    };
    return k[r < 0 ? 0 : r > 6 ? 6 : r];
}

struct LangData {
    std::vector<std::vector<const char*>> grammar;  // by level index
    std::vector<LevelPhrase> examples;              // by level index
    std::vector<const char*> vocab;                 // by level index
};

inline const std::vector<const char*>& CefrVocab() {
    static const std::vector<const char*> k = {"0 to 100 words", "about 500 words", "about 1,000 words",
                                               "about 2,000 words", "about 4,000 words", "about 8,000 words",
                                               "16,000+ words"};
    return k;
}

inline const LangData& DataFor(const std::string& code) {
    static const LangData en{
        {{"to be: I am, you are, it is", "greetings and polite words (hello, please, thank you)", "numbers 1 to 20 and the sounds of the alphabet"},
         {"present simple (I work, she works)", "there is / there are", "this, that, these, those", "can for ability and requests", "possessives (my, your, his, her)", "plural nouns and a / an / the"},
         {"past simple (regular and common irregular verbs)", "going to and will for plans", "comparatives and superlatives", "present continuous", "some, any, much, many", "prepositions of time and place"},
         {"present perfect vs past simple", "first and second conditionals", "must, have to, should", "relative clauses with who, which, that", "passive voice (present and past)", "used to for past habits"},
         {"third and mixed conditionals", "reported speech", "wish and if only", "passive with modals and reporting verbs", "phrasal verbs in context", "linking words for contrast and result (however, whereas, therefore)"},
         {"inversion for emphasis (Never have I...)", "cleft sentences (What I need is...)", "hedging and nuance with modal verbs", "idioms and collocations"},
         {"stylistic variation and rhetorical devices", "fine differences in register and connotation", "ellipsis, fronting and discourse markers"}},
        {{"Hello! My name is Sam.", "", ""},
         {"I live in a small flat near the station.", "", ""},
         {"Yesterday I went to the market and bought some fresh fruit.", "", ""},
         {"If the weather is nice tomorrow, we're going to have a picnic by the river.", "", ""},
         {"I'd have called you earlier if I had known that the meeting was cancelled.", "", ""},
         {"Had it not been for her persistence, the project would never have got off the ground.", "", ""},
         {"Whatever reservations one might harbour about the policy, its candour is, at the very least, refreshing.", "", ""}},
        CefrVocab()};

    static const LangData de{
        {{"greetings: Hallo, Guten Tag, Tschüss, Danke", "sein and heißen: Ich bin..., Ich heiße...", "the sounds ä ö ü ß and ch; numbers 1 to 10"},
         {"present tense of regular verbs, sein and haben", "noun gender (der, die, das) and plural basics", "nominative and accusative with ein and kein", "W-questions with the verb in second position", "möchten for polite requests", "numbers, time and days"},
         {"Perfekt with haben and sein", "Dativ with mit, bei, nach, zu and personal pronouns", "modal verbs (können, müssen, wollen, dürfen)", "separable verbs", "weil and dass (verb at the end)", "comparatives and adjective endings"},
         {"Präteritum of sein, haben and modals", "Konjunktiv II for wishes and politeness (würde, hätte, wäre)", "relative clauses", "passive voice (Vorgangspassiv)", "reflexive verbs", "two-way prepositions", "Genitiv basics"},
         {"Konjunktiv II in the past", "Partizip I and II as adjectives", "indirect speech (Konjunktiv I basics)", "nominalisation and Funktionsverbgefüge", "connectors (obwohl, trotzdem, deshalb, damit, um...zu)"},
         {"Konjunktiv I in news reporting", "extended participial phrases", "modal particles (doch, ja, mal, eben)", "formal written register and idioms"},
         {"stylistic nuance and rhetorical devices", "register shifts and dialect awareness", "literary and academic prose"}},
        {{"Hallo! Ich heiße Anna.", "", "Hello! My name is Anna."},
         {"Ich wohne in Berlin und arbeite in einem Büro.", "", "I live in Berlin and work in an office."},
         {"Gestern bin ich ins Kino gegangen, weil ich einen Film sehen wollte.", "", "Yesterday I went to the cinema because I wanted to see a film."},
         {"Wenn ich mehr Zeit hätte, würde ich öfter reisen.", "", "If I had more time, I would travel more often."},
         {"Obwohl das Wetter schlecht war, haben wir den Ausflug gemacht, damit die Kinder nicht enttäuscht sind.", "", "Although the weather was bad, we went on the trip so the children wouldn't be disappointed."},
         {"Dem Bericht zufolge soll der Minister die Entscheidung bereits letzte Woche getroffen haben.", "", "According to the report, the minister is said to have made the decision as early as last week."},
         {"Es bleibt dahingestellt, ob diese Maßnahme tatsächlich zu einer nachhaltigen Entlastung führen wird.", "", "Whether this measure will really bring lasting relief remains an open question."}},
        CefrVocab()};

    static const LangData fr{
        {{"greetings: Bonjour, Salut, Au revoir, Merci", "je m'appelle... / je suis...", "the sounds: nasal vowels, u vs ou, silent final letters; numbers 1 to 10"},
         {"être and avoir; regular -er verbs in the present", "gender and articles (le, la, les, un, une, des)", "adjective agreement and position", "negation ne... pas", "questions with est-ce que and intonation", "il y a, c'est, voilà"},
         {"passé composé with avoir and être", "near future (aller + infinitive)", "possessives and demonstratives", "partitive articles (du, de la, des)", "reflexive verbs", "direct and indirect object pronouns", "comparatives and superlatives"},
         {"imparfait vs passé composé", "conditionnel présent for politeness and hypotheses", "pronouns y and en", "relative pronouns qui, que, où, dont", "subjunctive after il faut que and vouloir que", "si-clauses (types 1 and 2)"},
         {"plus-que-parfait and conditionnel passé", "subjunctive after emotion and doubt", "passive voice and impersonal structures", "gérondif and participe présent", "indirect speech", "connectors (bien que, pourtant, afin que)"},
         {"subjonctif passé and recognising the passé simple", "emphasis with c'est... que", "idioms and register shifts"},
         {"stylistic and rhetorical effects", "formal vs familiar language and regional variants", "literary prose"}},
        {{"Bonjour ! Je m'appelle Léa.", "", "Hello! My name is Léa."},
         {"J'habite à Lyon et je travaille dans une petite école.", "", "I live in Lyon and work in a small school."},
         {"Hier, je suis allée au marché et j'ai acheté des fruits.", "", "Yesterday I went to the market and bought some fruit."},
         {"Si j'avais plus de temps, j'irais voir mes parents plus souvent.", "", "If I had more time, I would visit my parents more often."},
         {"Bien qu'il ait plu toute la journée, nous avons pu terminer la randonnée avant la nuit.", "", "Although it rained all day, we managed to finish the hike before nightfall."},
         {"C'est précisément cette exigence de clarté que l'auteur n'a jamais cessé de défendre.", "", "It is precisely this demand for clarity that the author never stopped defending."},
         {"Nul n'ignore que la sobriété du style, loin de l'appauvrir, confère à la phrase une rare densité.", "", "No one is unaware that sobriety of style, far from impoverishing a sentence, gives it a rare density."}},
        CefrVocab()};

    static const LangData es{
        {{"greetings: Hola, Buenos días, Adiós, Gracias", "me llamo... / soy...", "the sounds: rolled rr, ñ, silent h, five pure vowels; numbers 1 to 10"},
         {"ser vs estar (basics)", "present tense of regular -ar, -er, -ir verbs", "gender, plural and articles (el, la, los, las, un, una)", "adjective agreement", "tener and hay", "questions and negation with no"},
         {"pretérito indefinido of common verbs", "ir a + infinitive and the present continuous", "reflexive verbs and daily routine", "direct and indirect object pronouns", "gustar and similar verbs", "por vs para (basic)", "comparatives"},
         {"pretérito imperfecto vs indefinido", "pretérito perfecto", "future and conditional", "present subjunctive after quiero que, espero que", "imperative (tú and usted)", "relative clauses with que, donde, quien"},
         {"imperfect subjunctive and si-clauses", "pluperfect and conditional perfect", "subjunctive in adverbial clauses (cuando, aunque, para que)", "passive and se constructions", "reported speech", "connectors (sin embargo, a pesar de que, por lo tanto)"},
         {"subjunctive nuances (por más que, lo que sea)", "compound tenses of the subjunctive", "idioms and discourse markers", "emphatic and fronted constructions"},
         {"stylistic subtlety and literary registers", "regional variation", "rhetorical devices"}},
        {{"¡Hola! Me llamo Carlos.", "", "Hello! My name is Carlos."},
         {"Vivo en Madrid y trabajo en una tienda pequeña.", "", "I live in Madrid and work in a small shop."},
         {"Ayer fui al mercado y compré fruta fresca.", "", "Yesterday I went to the market and bought fresh fruit."},
         {"Cuando era niño, íbamos a la playa todos los veranos.", "", "When I was a child, we went to the beach every summer."},
         {"Si hubiera sabido que venías, habría preparado algo de comer.", "", "If I had known you were coming, I would have prepared something to eat."},
         {"Por más que lo intentara, no lograba que entendieran lo que realmente quería decir.", "", "However hard I tried, I couldn't get them to understand what I really meant."},
         {"Lejos de resolver la cuestión, la medida no hizo sino ahondar la desconfianza que pretendía disipar.", "", "Far from settling the matter, the measure only deepened the distrust it meant to dispel."}},
        CefrVocab()};

    static const LangData it{
        {{"greetings: Ciao, Buongiorno, Arrivederci, Grazie", "mi chiamo... / sono...", "the sounds: double consonants, gli, gn, c and g before e or i; numbers 1 to 10"},
         {"essere and avere; present of regular -are, -ere, -ire verbs", "gender and articles (il, lo, la, un, una)", "adjective agreement", "c'è / ci sono", "questions and negation with non", "volere, potere, dovere (basics)"},
         {"passato prossimo with avere and essere", "articulated prepositions (del, nella, sul)", "reflexive verbs", "object pronouns (lo, la, mi, ti)", "future simple and stare + gerund", "comparatives"},
         {"imperfetto vs passato prossimo", "condizionale presente", "ci and ne", "imperative", "relative pronouns (che, cui)", "congiuntivo presente after penso che, voglio che"},
         {"congiuntivo imperfetto and the periodo ipotetico", "trapassato prossimo and condizionale passato", "passive and si passivante", "indirect speech", "connectors (nonostante, sebbene, affinché)"},
         {"congiuntivo trapassato", "passato remoto in writing", "nuance with particles and idioms", "formal registers"},
         {"stylistic subtlety and literary registers", "regional variation", "rhetorical devices"}},
        {{"Ciao! Mi chiamo Giulia.", "", "Hi! My name is Giulia."},
         {"Abito a Roma e lavoro in un piccolo negozio.", "", "I live in Rome and work in a small shop."},
         {"Ieri sono andata al mercato e ho comprato della frutta.", "", "Yesterday I went to the market and bought some fruit."},
         {"Quando ero piccolo, andavamo al mare ogni estate.", "", "When I was little, we went to the sea every summer."},
         {"Se avessi saputo che venivi, avrei preparato qualcosa da mangiare.", "", "If I had known you were coming, I would have prepared something to eat."},
         {"Benché fosse stanco, volle terminare il lavoro prima che calasse la sera.", "", "Although he was tired, he wanted to finish the work before evening fell."},
         {"Non v'è chi non ravvisi, nella sobrietà di quella prosa, una singolare forza persuasiva.", "", "There is no one who does not recognise, in the sobriety of that prose, a singular persuasive force."}},
        CefrVocab()};

    static const LangData pt{
        {{"greetings: Oi, Olá, Bom dia, Tchau, Obrigado / Obrigada", "eu sou... / meu nome é...", "the sounds: nasal vowels (ão, ãe), lh, nh; numbers 1 to 10"},
         {"ser vs estar (basics)", "present tense of regular verbs", "gender, plural and articles (o, a, os, as, um, uma)", "tenho / tem and tem / há", "questions and negation with não", "contractions: no, na, do, da"},
         {"pretérito perfeito of common verbs", "ir + infinitive and estar + gerund", "reflexive verbs", "object pronouns", "possessives and demonstratives", "comparatives"},
         {"pretérito imperfeito vs perfeito", "future and conditional", "present subjunctive after quero que, espero que", "imperative", "relative pronouns", "personal infinitive (basics)"},
         {"imperfect subjunctive and conditional sentences", "pluperfect and compound tenses", "subjunctive in adverbial clauses (quando, embora, para que)", "passive voice", "connectors (no entanto, apesar de, portanto)"},
         {"future subjunctive", "personal infinitive nuances", "formal registers and mesoclisis", "idioms and discourse markers"},
         {"stylistic subtlety and literary registers", "regional variation", "rhetorical devices"}},
        {{"Oi! Meu nome é Ana.", "", "Hi! My name is Ana."},
         {"Eu moro em São Paulo e trabalho numa loja pequena.", "", "I live in São Paulo and work in a small shop."},
         {"Ontem eu fui ao mercado e comprei frutas frescas.", "", "Yesterday I went to the market and bought fresh fruit."},
         {"Quando eu era criança, a gente ia à praia todo verão.", "", "When I was a child, we went to the beach every summer."},
         {"Se eu soubesse que você vinha, teria preparado alguma coisa para comer.", "", "If I had known you were coming, I would have prepared something to eat."},
         {"Quando você chegar, me avise, para que eu possa buscar você na estação.", "", "When you arrive, let me know so I can pick you up at the station."},
         {"Longe de dissipar as dúvidas, a explicação só fez adensar a desconfiança que se pretendia afastar.", "", "Far from dispelling doubts, the explanation only thickened the distrust it meant to remove."}},
        CefrVocab()};

    static const LangData ru{
        {{"the Cyrillic alphabet and reading rules", "greetings: Привет, Здравствуйте, До свидания, Спасибо", "Меня зовут... / Я...; numbers 1 to 10"},
         {"present tense of verbs (first and second conjugation)", "noun gender and the nominative", "accusative for direct objects", "prepositional case with в and на for location", "adjective agreement", "questions and negation (не, нет)", "у меня есть"},
         {"past tense and future with буду", "genitive: absence, quantity, possession", "dative: to whom, and нравиться", "instrumental basics (professions, с + instrumental)", "verbs of motion basics (идти, ехать)", "comparatives"},
         {"verb aspect: perfective vs imperfective", "all six cases in the plural", "prefixed verbs of motion", "conditional with бы and wishes", "relative clauses with который", "reflexive verbs and impersonal sentences"},
         {"participles and verbal adverbs (деепричастия)", "reported speech and conjunctions (хотя, чтобы, поскольку)", "passive and reflexive-passive forms", "numerals with cases"},
         {"stylistic nuance and word order", "aspect in the imperative and in negation", "formal written register and idioms"},
         {"stylistic subtlety, literary and colloquial registers", "rhetorical devices"}},
        {{"Привет! Меня зовут Анна.", "Privet! Menya zovut Anna.", "Hi! My name is Anna."},
         {"Я живу в Москве и работаю в магазине.", "Ya zhivu v Moskve i rabotayu v magazine.", "I live in Moscow and work in a shop."},
         {"Вчера я ходил на рынок и купил свежие фрукты.", "Vchera ya khodil na rynok i kupil svezhiye frukty.", "Yesterday I went to the market and bought fresh fruit."},
         {"Если завтра будет хорошая погода, мы поедем за город.", "", "If the weather is good tomorrow, we'll go out of town."},
         {"Хотя шёл дождь, мы решили дойти пешком, чтобы не опоздать.", "", "Although it was raining, we decided to walk so as not to be late."},
         {"Не будь он так упрям, нам не пришлось бы начинать всё сначала.", "", "Had he not been so stubborn, we wouldn't have had to start all over again."},
         {"Сколько бы ни твердили об обратном, подлинная простота даётся лишь ценой долгого труда.", "", "However much people insist otherwise, true simplicity comes only at the price of long labour."}},
        CefrVocab()};

    static const LangData ja{
        {{"hiragana and katakana basics and the sounds (long vowels, small っ)", "greetings: こんにちは、ありがとう、すみません、さようなら", "わたしは…です for names", "numbers 1 to 10"},
         {"particles は, が, を, に, で, の, も", "です / ます polite present and negative (ません)", "これ, それ, あれ, ここ, どこ", "い-adjectives and な-adjectives", "numbers, time and counters (〜つ, 〜人, 〜時)", "あります and います for existence", "〜たいです (want to)"},
         {"て-form: 〜てください, 〜ています, 〜てもいいです", "past tense (〜ました, 〜かった, 〜でした)", "plain form (dictionary and ない-form) in casual speech", "〜たことがあります and 〜たり〜たりする", "〜と思います and 〜と言いました", "potential form and 〜ながら", "comparison (〜より, 〜のほうが)", "reasons with 〜から and 〜ので"},
         {"passive and causative (られる, させる)", "conditionals: 〜たら, 〜ば, 〜と, 〜なら", "〜ようにする, 〜ことにする, 〜ことになる", "〜そうです, 〜らしい, 〜ようだ", "volitional (〜よう) and 〜つもり", "giving and receiving (あげる, くれる, もらう, 〜てあげる)"},
         {"formal connectors: 〜にもかかわらず, 〜わけではない, 〜に対して", "〜ものの, 〜ながらも, 〜つつ, 〜からこそ", "keigo basics (いらっしゃる, 申す, お〜になる)", "judgement: 〜に違いない, 〜かねない, 〜ざるを得ない", "nominalisation and written style"},
         {"advanced literary grammar: 〜をおいて, 〜なくして, 〜ならでは, 〜といえども", "full keigo and business Japanese", "nuance and set expressions", "四字熟語 and proverbs"}},
        {{"こんにちは。わたしはサムです。", "こんにちは。わたしはサムです。", "Hello. I am Sam."},
         {"私は毎日、学校で日本語を勉強します。", "わたしはまいにち、がっこうでにほんごをべんきょうします。", "I study Japanese at school every day."},
         {"昨日、友達と映画を見に行きました。とても面白かったです。", "きのう、ともだちとえいがをみにいきました。とてもおもしろかったです。", "Yesterday I went to see a film with a friend. It was very interesting."},
         {"もし時間があったら、来週京都へ旅行に行くつもりです。", "もしじかんがあったら、らいしゅうきょうとへりょこうにいくつもりです。", "If I have time, I plan to travel to Kyoto next week."},
         {"忙しいにもかかわらず、彼は毎日欠かさず運動をしているそうです。", "いそがしいにもかかわらず、かれはまいにちかかさずうんどうをしているそうです。", "I hear that despite being busy he exercises every single day."},
         {"彼の努力なくして、このプロジェクトの成功はあり得なかっただろう。", "かれのどりょくなくして、このぷろじぇくとのせいこうはありえなかっただろう。", "Without his efforts, the success of this project would not have been possible."}},
        {"about 50 words plus the kana", "about 800 words, 100 kanji", "about 1,500 words, 300 kanji", "about 3,750 words, 650 kanji",
         "about 6,000 words, 1,000 kanji", "about 10,000 words, 2,000 kanji"}};

    static const LangData zh{
        {{"pinyin initials, finals and the four tones (plus the neutral tone)", "greetings: 你好, 谢谢, 再见, 对不起", "我是... and 我叫...; numbers 1 to 10"},
         {"subject-verb-object word order", "是 sentences and negation with 不 and 没", "有 and 在 for possession and location", "measure words (个, 本, 杯)", "question particle 吗 and question words 什么, 谁, 哪", "numbers, dates and time", "想 and 要 for wants"},
         {"aspect particles 了 and 过", "comparison with 比 and 一样", "adverbs 都, 也, 很, 太, 还", "degree complement with 得 (跑得快)", "因为...所以...", "能, 会, 可以", "ongoing action with 在 and 着"},
         {"把 sentences", "被 passive", "result complements (看见, 听懂) and direction complements (走出去)", "越来越 and 一边...一边...", "如果...就... and 虽然...但是...", "reduplication of verbs and adjectives"},
         {"potential complements (听得懂, 听不懂)", "是...的 for emphasis", "连...也 / 都 and 甚至", "即使...也... and 不但...而且...", "pivot sentences with 请, 让, 使", "common four-character idioms (成语)"},
         {"formal written connectors (然而, 因此, 尽管, 何况)", "classical particles in set phrases (之, 其, 而)", "complex attributives with 的", "rhetorical questions (难道...吗)", "把 and 被 with abstract subjects"},
         {"literary and formal registers, 成语 and 俗语", "parallelism and rhetorical devices", "idioms from classical Chinese"}},
        {{"你好！我叫山姆。", "Nǐ hǎo! Wǒ jiào Shānmǔ.", "Hello! My name is Sam."},
         {"我每天在学校学习中文。", "Wǒ měitiān zài xuéxiào xuéxí Zhōngwén.", "I study Chinese at school every day."},
         {"昨天我和朋友去看了电影，电影很有意思。", "Zuótiān wǒ hé péngyou qù kàn le diànyǐng, diànyǐng hěn yǒuyìsi.", "Yesterday I went to see a film with a friend; it was very interesting."},
         {"如果明天天气好，我们打算去公园野餐。", "Rúguǒ míngtiān tiānqì hǎo, wǒmen dǎsuàn qù gōngyuán yěcān.", "If the weather is good tomorrow, we plan to have a picnic in the park."},
         {"虽然这家餐厅很贵，但是他们的菜做得非常地道，所以很多人愿意排队。", "Suīrán zhè jiā cāntīng hěn guì, dànshì tāmen de cài zuò de fēicháng dìdao, suǒyǐ hěn duō rén yuànyì páiduì.", "Although this restaurant is expensive, the food is very authentic, so many people are happy to queue."},
         {"尽管面临诸多困难，他们依然坚持把这个项目做到了最好。", "Jǐnguǎn miànlín zhūduō kùnnan, tāmen yīrán jiānchí bǎ zhège xiàngmù zuò dào le zuì hǎo.", "Despite many difficulties, they persisted and brought the project to the best possible standard."},
         {"这篇文章言简意赅，看似平淡，实则字字珠玑。", "Zhè piān wénzhāng yánjiǎn-yìgāi, kàn sì píngdàn, shí zé zì zì zhūjī.", "This essay is concise yet complete; it looks plain, but every word is a gem."}},
        {"pinyin and about 30 words", "about 150 words", "about 300 words", "about 600 words", "about 1,200 words",
         "about 2,500 words", "about 5,000 words"}};

    if (code == "de") return de;
    if (code == "fr") return fr;
    if (code == "es") return es;
    if (code == "it") return it;
    if (code == "pt") return pt;
    if (code == "ru") return ru;
    if (code == "ja") return ja;
    if (code == "zh") return zh;
    return en;
}

}  // namespace detail

inline LevelProfile ProfileFor(const Language& lang, int level_index) {
    const int n = static_cast<int>(lang.levels.size());
    if (level_index < 0 || level_index >= n) level_index = 0;
    const detail::LangData& d = detail::DataFor(lang.code);
    const detail::RankText& rt = detail::Rank(level_index);  // every scale lines up index-for-index with CEFR ranks

    LevelProfile p;
    p.label = lang.levels[static_cast<size_t>(level_index)];
    p.rank = level_index;
    p.title = rt.title;
    p.can_do = rt.can_do;
    p.sentence = rt.sentence;
    p.avoid = rt.avoid;
    p.english_pct = rt.english_pct;
    p.suggestions = rt.suggestions;
    p.vocab = d.vocab[static_cast<size_t>(level_index)];
    p.new_grammar = d.grammar[static_cast<size_t>(level_index)];
    p.example = d.examples[static_cast<size_t>(level_index)];
    p.show_reading = lang.reading_until >= 0 && level_index <= lang.reading_until;
    p.reveal_meaning = level_index >= 4;
    // Low levels list everything met so far. From the intermediate level on the list would swamp a small
    // model, so it names this level's and the previous level's points and treats the rest as known.
    const int from = level_index >= 3 ? level_index - 1 : 0;
    if (from > 0) p.known_grammar = "all earlier grammar, in particular: ";
    for (int i = from; i <= level_index; ++i) {
        for (const char* g : d.grammar[static_cast<size_t>(i)]) {
            if (!p.known_grammar.empty() && p.known_grammar.back() != ' ') p.known_grammar += "; ";
            p.known_grammar += g;
        }
    }
    return p;
}

}  // namespace coach::coach

#endif  // COACH_COACH_LEVELS_H
