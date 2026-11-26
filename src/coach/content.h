// content.h - things the app knows without asking the model:
//   * the Starter phrasebook (what to say on day one, per language),
//   * the course units for the Learn kind,
//   * role-play scenarios, cast templates and name pools.
//
// Hand-written on purpose. A complete beginner's very first screen is
// correct, instant and listenable no matter which model is installed.

#ifndef COACH_COACH_CONTENT_H
#define COACH_COACH_CONTENT_H

#include <string>
#include <vector>

#include "coach/languages.h"
#include "coach/levels.h"

namespace coach::coach {

// ---- Starter phrasebook ---------------------------------------------------------------
inline const std::vector<LevelPhrase>& Phrasebook(const std::string& code) {
    static const std::vector<LevelPhrase> none;
    static const std::vector<LevelPhrase> de = {
        {"Hallo", "", "Hello"}, {"Auf Wiedersehen", "", "Goodbye"}, {"Bitte", "", "Please / You're welcome"},
        {"Danke", "", "Thank you"}, {"Entschuldigung", "", "Sorry / Excuse me"}, {"Ja", "", "Yes"}, {"Nein", "", "No"},
        {"Ich verstehe nicht.", "", "I don't understand."}, {"Sprechen Sie Englisch?", "", "Do you speak English?"},
        {"Ich heiße …", "", "My name is …"}, {"Was kostet das?", "", "How much is it?"},
        {"Wo ist die Toilette?", "", "Where is the toilet?"}};
    static const std::vector<LevelPhrase> fr = {
        {"Bonjour", "", "Hello"}, {"Au revoir", "", "Goodbye"}, {"S'il vous plaît", "", "Please"}, {"Merci", "", "Thank you"},
        {"Excusez-moi", "", "Excuse me / Sorry"}, {"Oui", "", "Yes"}, {"Non", "", "No"},
        {"Je ne comprends pas.", "", "I don't understand."}, {"Parlez-vous anglais ?", "", "Do you speak English?"},
        {"Je m'appelle …", "", "My name is …"}, {"Combien ça coûte ?", "", "How much is it?"},
        {"Où sont les toilettes ?", "", "Where is the toilet?"}};
    static const std::vector<LevelPhrase> es = {
        {"Hola", "", "Hello"}, {"Adiós", "", "Goodbye"}, {"Por favor", "", "Please"}, {"Gracias", "", "Thank you"},
        {"Perdón", "", "Sorry / Excuse me"}, {"Sí", "", "Yes"}, {"No", "", "No"}, {"No entiendo.", "", "I don't understand."},
        {"¿Habla inglés?", "", "Do you speak English?"}, {"Me llamo …", "", "My name is …"},
        {"¿Cuánto cuesta?", "", "How much is it?"}, {"¿Dónde está el baño?", "", "Where is the toilet?"}};
    static const std::vector<LevelPhrase> it = {
        {"Ciao", "", "Hello / Bye"}, {"Arrivederci", "", "Goodbye"}, {"Per favore", "", "Please"}, {"Grazie", "", "Thank you"},
        {"Scusi", "", "Excuse me / Sorry"}, {"Sì", "", "Yes"}, {"No", "", "No"}, {"Non capisco.", "", "I don't understand."},
        {"Parla inglese?", "", "Do you speak English?"}, {"Mi chiamo …", "", "My name is …"},
        {"Quanto costa?", "", "How much is it?"}, {"Dov'è il bagno?", "", "Where is the toilet?"}};
    static const std::vector<LevelPhrase> pt = {
        {"Olá", "", "Hello"}, {"Tchau", "", "Goodbye"}, {"Por favor", "", "Please"}, {"Obrigado / Obrigada", "", "Thank you (m / f)"},
        {"Desculpe", "", "Sorry / Excuse me"}, {"Sim", "", "Yes"}, {"Não", "", "No"}, {"Não entendo.", "", "I don't understand."},
        {"Você fala inglês?", "", "Do you speak English?"}, {"Meu nome é …", "", "My name is …"},
        {"Quanto custa?", "", "How much is it?"}, {"Onde fica o banheiro?", "", "Where is the toilet?"}};
    static const std::vector<LevelPhrase> ru = {
        {"Здравствуйте", "Zdravstvuyte", "Hello"}, {"До свидания", "Do svidaniya", "Goodbye"},
        {"Пожалуйста", "Pozhaluysta", "Please / You're welcome"}, {"Спасибо", "Spasibo", "Thank you"},
        {"Извините", "Izvinite", "Sorry / Excuse me"}, {"Да", "Da", "Yes"}, {"Нет", "Net", "No"},
        {"Я не понимаю.", "Ya ne ponimayu.", "I don't understand."},
        {"Вы говорите по-английски?", "Vy govorite po-angliyski?", "Do you speak English?"},
        {"Меня зовут …", "Menya zovut …", "My name is …"}, {"Сколько это стоит?", "Skolko eto stoit?", "How much is it?"},
        {"Где туалет?", "Gde tualet?", "Where is the toilet?"}};
    static const std::vector<LevelPhrase> ja = {
        {"こんにちは", "こんにちは", "Hello"}, {"さようなら", "さようなら", "Goodbye"},
        {"お願いします", "おねがいします", "Please"}, {"ありがとうございます", "ありがとうございます", "Thank you"},
        {"すみません", "すみません", "Excuse me / Sorry"}, {"はい", "はい", "Yes"}, {"いいえ", "いいえ", "No"},
        {"わかりません。", "わかりません。", "I don't understand."},
        {"英語を話せますか？", "えいごをはなせますか？", "Can you speak English?"},
        {"私は…です。", "わたしは…です。", "I am …"}, {"いくらですか？", "いくらですか？", "How much is it?"},
        {"トイレはどこですか？", "トイレはどこですか？", "Where is the toilet?"}};
    static const std::vector<LevelPhrase> zh = {
        {"你好", "Nǐ hǎo", "Hello"}, {"再见", "Zàijiàn", "Goodbye"}, {"请", "Qǐng", "Please"}, {"谢谢", "Xièxie", "Thank you"},
        {"对不起", "Duìbuqǐ", "Sorry"}, {"对", "Duì", "Yes / Correct"}, {"不对", "Bú duì", "No / Incorrect"},
        {"我听不懂。", "Wǒ tīng bu dǒng.", "I don't understand (what I hear)."},
        {"你会说英语吗？", "Nǐ huì shuō Yīngyǔ ma?", "Do you speak English?"},
        {"我叫…", "Wǒ jiào …", "My name is …"}, {"多少钱？", "Duōshao qián?", "How much is it?"},
        {"厕所在哪儿？", "Cèsuǒ zài nǎr?", "Where is the toilet?"}};
    if (code == "de") return de;
    if (code == "fr") return fr;
    if (code == "es") return es;
    if (code == "it") return it;
    if (code == "pt") return pt;
    if (code == "ru") return ru;
    if (code == "ja") return ja;
    if (code == "zh") return zh;
    return none;
}

// ---- Course units --------------------------------------------------------------------------
struct Unit {
    std::string title;
    std::string goal;  // "You will be able to ..."
    std::string theme; // vocabulary theme handed to the tutor
};

inline std::vector<Unit> UnitsFor(const Language& lang, int level_index) {
    const std::string code = lang.code;
    auto U = [](const char* t, const char* g, const char* th) { return Unit{t, g, th}; };
    switch (level_index) {
        case 0: {
            std::vector<Unit> u;
            if (code == "ja") {
                u.push_back(U("Hiragana I", "read and say the first hiragana: vowels and the k, s, t, n rows", "hiragana あ-の with sample words"));
                u.push_back(U("Hiragana II", "read the h, m, y, r, w rows and ん", "hiragana は-ん with sample words"));
                u.push_back(U("Katakana basics", "recognise katakana, used for foreign words", "katakana for foreign words (コーヒー, ホテル)"));
            } else if (code == "zh") {
                u.push_back(U("Pinyin and tones", "pronounce initials, finals and the four tones", "pinyin sounds with tone examples (mā má mǎ mà)"));
            } else if (code == "ru") {
                u.push_back(U("The alphabet I", "read the Cyrillic letters that look like Latin ones", "Cyrillic letters А К М О Т and friendly words"));
                u.push_back(U("The alphabet II", "read the remaining letters and know the reading rules", "the rest of Cyrillic, stress and vowel reduction"));
            } else {
                u.push_back(U("Sounds and first words", "say hello and goodbye and pronounce the key sounds", "greetings and the trickiest sounds"));
            }
            u.push_back(U("Greetings and names", "greet people and say your name", "greetings, names, polite words"));
            u.push_back(U("Numbers 1 to 10", "count, and say your age and a phone digit", "numbers 1-10"));
            u.push_back(U("Please, thank you, sorry", "be polite and ask for help", "polite phrases, I don't understand, do you speak English"));
            u.push_back(U("Ordering a drink", "order a drink and ask the price", "drinks, prices, please"));
            return u;
        }
        case 1:
            return {U("About me", "say where you are from, your job and your age", "countries, jobs, age"),
                    U("Family and friends", "talk about your family", "family members, possessives"),
                    U("Food and drink", "say what you like and order a meal", "food, likes and dislikes"),
                    U("Daily routine and time", "tell the time and describe a normal day", "time, daily verbs"),
                    U("Shopping and prices", "ask for things and understand prices", "shops, clothes, numbers to 100"),
                    U("Places and directions", "ask where something is and understand the answer", "town places, left, right, straight"),
                    U("My home", "describe where you live", "rooms, furniture, there is / there are"),
                    U("Weather and seasons", "talk about the weather", "weather, seasons, months")};
        case 2:
            return {U("Last weekend", "say what you did in the past", "past events, time expressions"),
                    U("Travel and transport", "buy tickets and describe a trip", "transport, tickets, hotels"),
                    U("Health and body", "say what hurts and see a doctor", "body parts, symptoms, pharmacy"),
                    U("School and work", "describe your studies or job", "jobs, workplace, studies"),
                    U("Describing people", "describe looks, clothes and character", "appearance, clothes, personality"),
                    U("Plans and invitations", "invite someone and make plans", "invitations, accepting, declining"),
                    U("At the restaurant", "order, ask questions and complain politely", "menus, requests, the bill"),
                    U("Phone and messages", "write short messages and make calls", "messages, appointments, phone phrases")};
        case 3:
            return {U("Stories and experiences", "tell a story in the past", "narrative, sequence words"),
                    U("Work and careers", "talk about your career and goals", "careers, skills, interviews"),
                    U("Technology", "explain how you use technology", "devices, internet, problems"),
                    U("News and opinions", "give and justify an opinion", "news, agreeing, disagreeing"),
                    U("Dreams and what ifs", "talk about hypothetical situations", "wishes, conditions, advice"),
                    U("Environment and city life", "discuss everyday issues", "environment, transport, housing"),
                    U("Culture and traditions", "describe customs and festivals", "traditions, festivals, food culture"),
                    U("Problems and complaints", "solve a problem and complain effectively", "services, refunds, complaints")};
        case 4:
            return {U("Making an argument", "structure and defend a point of view", "arguments, concessions, evidence"),
                    U("Society and media", "discuss social issues critically", "media, politics, society"),
                    U("Business meetings", "take part in a meeting", "proposals, negotiation, deadlines"),
                    U("Science and innovation", "explain a process or invention", "science, research, trends"),
                    U("History and memory", "discuss the past and its causes", "history, causes and effects"),
                    U("Ethics and choices", "debate a dilemma", "ethics, responsibility, consequences")};
        case 5:
            return {U("Abstract debate", "argue about abstract ideas with nuance", "abstract concepts, hedging"),
                    U("Professional writing", "write formal emails and reports", "formal register, structure"),
                    U("Humour and irony", "understand and use irony and wordplay", "irony, understatement, idiom"),
                    U("Literature and style", "analyse style and tone", "style, tone, figurative language")};
        default:
            return {U("Register and rhetoric", "adapt tone to any audience", "register, rhetoric"),
                    U("Idiom and nuance", "use idioms and fine shades of meaning", "idioms, connotation"),
                    U("Academic discourse", "write and speak academically", "academic argument, citation, hedging")};
    }
}

// ---- Role-play ------------------------------------------------------------------------------
struct CastTemplate {
    const char* role;
    const char* personality;
    char gender;  // 'f' or 'm'
    const char* formality;  // "casual" | "polite" | "formal"
};

struct Scenario {
    const char* id;
    const char* title;
    const char* setting;    // where and what is happening
    const char* your_role;
    std::vector<CastTemplate> cast;  // up to 5, in the order they are added
};

inline const std::vector<Scenario>& Scenarios() {
    static const std::vector<Scenario> k = {
        {"cafe", "Ordering at a café", "A busy café at lunchtime.", "a customer",
         {{"Barista", "friendly, quick, a little chatty", 'f', "polite"},
          {"A friend sitting with you", "relaxed, curious, makes jokes", 'm', "casual"},
          {"Another customer in the queue", "slightly impatient but kind", 'm', "polite"},
          {"Cashier", "efficient and cheerful", 'f', "polite"}}},
        {"restaurant", "Dinner at a restaurant", "A restaurant on a Saturday evening.", "a guest",
         {{"Waiter", "professional, helpful, suggests dishes", 'm', "polite"},
          {"A friend dining with you", "hungry, indecisive, funny", 'f', "casual"},
          {"The manager", "apologetic and formal when something goes wrong", 'f', "formal"},
          {"Another friend", "picky eater with many questions", 'm', "casual"}}},
        {"airport", "Airport check-in", "A busy international airport before a flight.", "a passenger",
         {{"Check-in agent", "brisk, follows the rules, polite", 'f', "formal"},
          {"Security officer", "serious, gives short instructions", 'm', "formal"},
          {"A fellow passenger", "nervous traveller who likes to talk", 'f', "casual"}}},
        {"hotel", "Hotel check-in", "A hotel reception late in the afternoon. There is a small problem with the booking.", "a guest",
         {{"Receptionist", "polite, apologetic, offers solutions", 'f', "formal"},
          {"Another guest", "in a hurry and complaining", 'm', "polite"},
          {"Porter", "helpful, gives tips about the city", 'm', "polite"}}},
        {"market", "Shopping at a market", "An open-air market. You want fruit, a gift and a good price.", "a shopper",
         {{"Fruit seller", "loud, friendly, loves to bargain", 'm', "casual"},
          {"Souvenir seller", "persuasive, flatters customers", 'f', "polite"},
          {"A local shopper", "knows the best stalls and gives advice", 'f', "casual"}}},
        {"party", "Meeting people at a party", "A friend's birthday party. You do not know most guests.", "a guest",
         {{"The host", "welcoming, introduces everyone", 'f', "casual"},
          {"A guest who loves travel", "adventurous, asks lots of questions", 'm', "casual"},
          {"A guest who works in tech", "shy, talks more about work", 'm', "polite"},
          {"A guest who loves music", "enthusiastic and opinionated", 'f', "casual"},
          {"The host's older relative", "traditional, curious about your life", 'f', "polite"}}},
        {"interview", "Job interview", "A job interview for a role you really want.", "the candidate",
         {{"Interviewer", "professional, asks follow-up questions", 'f', "formal"},
          {"HR manager", "friendly, asks about salary and availability", 'm', "formal"},
          {"Team lead", "direct, tests your skills", 'm', "formal"}}},
        {"doctor", "At the doctor's", "A clinic. You have been feeling unwell for three days.", "the patient",
         {{"Doctor", "calm, asks precise questions, gives advice", 'f', "formal"},
          {"Receptionist", "organised, asks for details and insurance", 'm', "polite"},
          {"Nurse", "kind and reassuring", 'f', "polite"}}},
        {"lost", "Lost in the city", "You are lost in an unfamiliar city and your phone battery is dead.", "a tourist",
         {{"A passer-by", "helpful but gives complicated directions", 'm', "polite"},
          {"A shop assistant", "calm, offers to draw a map", 'f', "polite"},
          {"A taxi driver", "talkative, suggests tourist spots", 'm', "casual"},
          {"A police officer", "serious and efficient", 'f', "formal"}}},
        {"meeting", "Team project meeting", "A meeting to plan a project with a tight deadline.", "a team member",
         {{"Team leader", "organised, wants clear decisions", 'f', "polite"},
          {"Colleague who disagrees", "cautious, raises risks", 'm', "polite"},
          {"Enthusiastic colleague", "full of ideas, interrupts", 'f', "casual"}}},
        {"flat", "Renting a flat", "You are viewing a flat you might rent.", "a prospective tenant",
         {{"Letting agent", "persuasive, highlights every positive", 'm', "polite"},
          {"Current tenant", "honest about the problems", 'f', "casual"},
          {"Landlord", "strict about rules and deposit", 'm', "formal"}}},
    };
    return k;
}

inline const std::vector<std::string>& NamePool(const std::string& code, char gender) {
    static const std::vector<std::string> en_f = {"Emma", "Olivia", "Chloe", "Grace"}, en_m = {"James", "Oliver", "Jack", "Henry"},
        de_f = {"Anna", "Lena", "Sophie", "Marie"}, de_m = {"Lukas", "Jonas", "Felix", "Max"},
        fr_f = {"Léa", "Camille", "Chloé", "Manon"}, fr_m = {"Louis", "Hugo", "Lucas", "Jules"},
        es_f = {"Lucía", "Sofía", "Carmen", "Marta"}, es_m = {"Carlos", "Javier", "Diego", "Pablo"},
        it_f = {"Giulia", "Chiara", "Francesca", "Sara"}, it_m = {"Marco", "Luca", "Matteo", "Paolo"},
        pt_f = {"Ana", "Beatriz", "Mariana", "Júlia"}, pt_m = {"João", "Pedro", "Lucas", "Rafael"},
        ru_f = {"Анна", "Мария", "Ольга", "Елена"}, ru_m = {"Иван", "Дмитрий", "Сергей", "Алексей"},
        ja_f = {"さくら", "ゆい", "あかり", "みなみ"}, ja_m = {"たろう", "けんた", "ひろし", "だいき"},
        zh_f = {"小雨", "王芳", "李梅", "张丽"}, zh_m = {"李明", "王强", "小刚", "陈伟"};
    const bool f = gender == 'f';
    if (code == "de") return f ? de_f : de_m;
    if (code == "fr") return f ? fr_f : fr_m;
    if (code == "es") return f ? es_f : es_m;
    if (code == "it") return f ? it_f : it_m;
    if (code == "pt") return f ? pt_f : pt_m;
    if (code == "ru") return f ? ru_f : ru_m;
    if (code == "ja") return f ? ja_f : ja_m;
    if (code == "zh") return f ? zh_f : zh_m;
    return f ? en_f : en_m;
}

}  // namespace coach::coach

#endif  // COACH_COACH_CONTENT_H
