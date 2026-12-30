"""career_rivals.py: the twelve rivals of career_race.py: who they are, how they drive, what they drive and what they say. Data only.

A rival: name, track, laps, what a win pays; how well it brakes and corners against the skill of its place in the ladder; the cars it
likes (makers, years, driven wheels; car_race.py takes one of them as strong as its place asks for, or any other car where there is none);
three lines: before the race, beaten, and when it wins."""

LANGS = ("en", "zh", "es", "pt-br", "fr", "it", "de", "ru")

GERMAN = ("Volkswagen", "Audi", "BMW", "Mercedes-Benz", "AMG Mercedes", "Opel", "RUF")
BRITISH = ("Lotus", "TVR", "MG", "Triumph", "Jaguar", "Aston Martin", "Lister", "Caterham", "Ginetta", "Jensen", "Mini", "MINI", "Vauxhall")
AMERICAN = ("Chevrolet", "Dodge", "Ford", "Shelby", "Pontiac", "Plymouth", "Buick", "Mercury", "Chrysler", "Cadillac", "Saleen", "Callaway")
SMALL = ("Fiat", "Alfa Romeo", "Volkswagen", "Mini", "MINI", "Renault", "Peugeot", "Citroën", "Autobianchi", "Lancia", "Triumph", "Alpine", "Abarth")
ITALIAN = ("Ferrari", "Lamborghini", "Maserati", "Pagani", "Alfa Romeo", "Lancia", "Cizeta")
TUNERS = ("Nissan", "Toyota", "Mazda", "HKS", "Mine's", "NISMO", "Amuse", "Spoon", "RE Amemiya", "BLITZ", "Tommykaira", "Opera Performance", "Tom's", "TRIAL")

RIVALS = [
    {"name": "Nora Vance", "track": "autumn", "laps": 2, "prize": 3000, "brakes": -6, "corners": 6,
     "makers": SMALL, "years": (1945, 1985), "drive": ""},
    {"name": "Milo Garrick", "track": "tsukuba", "laps": 3, "prize": 5000, "brakes": 6, "corners": 2,
     "makers": ("Suzuki", "Daihatsu", "Honda", "Mazda", "Toyota"), "years": (1979, 1999), "drive": ""},
    {"name": "Ida Brandt", "track": "suzuka_east", "laps": 3, "prize": 8000, "brakes": 8, "corners": -4,
     "makers": GERMAN, "years": (1970, 2010), "drive": ""},
    {"name": "Theo Marsh", "track": "grandvalley_east", "laps": 3, "prize": 12000, "brakes": -6, "corners": 6,
     "makers": BRITISH, "years": (1955, 2010), "drive": ""},
    {"name": "Lena Okafor", "track": "deepforest", "laps": 3, "prize": 16000, "brakes": 0, "corners": 10,
     "makers": ("Mazda", "Honda", "Toyota", "Acura", "Lotus"), "years": (1985, 2010), "drive": "FR MR"},
    {"name": "Ruben Salt", "track": "laguna", "laps": 3, "prize": 22000, "brakes": -10, "corners": -2,
     "makers": AMERICAN, "years": (1955, 1979), "drive": ""},
    {"name": "Petra Lind", "track": "trialmt", "laps": 3, "prize": 30000, "brakes": 4, "corners": 8,
     "makers": ("Subaru", "Mitsubishi", "Lancia", "Audi", "Ford", "Peugeot", "Nissan"), "years": (1980, 2010), "drive": "4WD"},
    {"name": "Owen Thorne", "track": "rome", "laps": 3, "prize": 40000, "brakes": 6, "corners": -10,
     "makers": AMERICAN, "years": (1990, 2010), "drive": ""},
    {"name": "Aiko Tani", "track": "monza", "laps": 2, "prize": 55000, "brakes": 2, "corners": 6,
     "makers": TUNERS, "years": (1989, 2010), "drive": ""},
    {"name": "Viktor Hale", "track": "grandvalley", "laps": 3, "prize": 75000, "brakes": 6, "corners": -2,
     "makers": GERMAN, "years": (1985, 2010), "drive": ""},
    {"name": "Mara Quill", "track": "suzuka", "laps": 3, "prize": 100000, "brakes": -2, "corners": 6,
     "makers": ITALIAN, "years": (1966, 2010), "drive": ""},
    {"name": "Silas Crane", "track": "nurburgring", "laps": 1, "prize": 150000, "brakes": 6, "corners": 6,
     "makers": (), "years": (0, 0), "drive": ""},
]

# (before the race, beaten, wins) in each language, in the order of RIVALS.
SAYS = {
"en": [
    ("My gran taught me in this car.", "Gran will laugh. Take it.", "Gran says hello."),
    ("A light car. Nothing else matters.", "Fine. Something else matters.", "Light is right."),
    ("I brake once a lap.", "Twice today. Well driven.", "Once a lap. See?"),
    ("It leaks oil. It still wins.", "It leaks on your drive now.", "Mind the oil."),
    ("Smooth is fast. Watch.", "That was smooth. Here are the keys.", "Smooth. Every time."),
    ("Eight cylinders and no plan.", "Next time I bring a plan.", "Who needs a plan?"),
    ("I learned on gravel. This is easy.", "Gravel next time.", "Tarmac is easy."),
    ("You take the corners. I take the rest.", "You took the rest too.", "Nice corners, though."),
    ("I built this engine myself.", "Change the oil every 3,000 km.", "Good engine. I built it."),
    ("Nobody has passed me here.", "Now somebody has.", "Still nobody."),
    ("You will hear me at the start. Then no more.", "I heard you coming.", "Quiet back there?"),
    ("One lap decides it.", "One lap. You decided it.", "One lap was enough."),
],
"zh": [
    ("奶奶就是用这辆车教我开的。", "奶奶会笑的。车归你了。", "奶奶向你问好。"),
    ("车够轻就行，别的不重要。", "好吧，别的也重要。", "轻才是王道。"),
    ("我一圈只踩一次刹车。", "今天踩了两次。开得好。", "一圈一次，看到了吧？"),
    ("它漏油，但照样赢。", "以后它在你家门口漏油了。", "小心地上的油。"),
    ("平顺就是快。看好了。", "真平顺。钥匙给你。", "平顺，每次都是。"),
    ("八个气缸，没有计划。", "下次我带个计划来。", "谁需要计划？"),
    ("我是在砂石路上学的，这个简单。", "下次比砂石路。", "柏油路很简单。"),
    ("弯道归你，其余归我。", "其余也归你了。", "不过弯过得不错。"),
    ("这台引擎是我自己装的。", "每 3000 公里换一次机油。", "好引擎，我装的。"),
    ("在这里没人超过我。", "现在有了。", "还是没有人。"),
    ("起步时你能听到我，之后就听不到了。", "我听到你追上来了。", "后面安静吗？"),
    ("一圈定胜负。", "一圈，你赢了。", "一圈就够了。"),
],
"es": [
    ("Mi abuela me enseñó con este coche.", "La abuela se va a reír. Es tuyo.", "Saludos de la abuela."),
    ("Un coche ligero. Lo demás da igual.", "Vale. Lo demás también cuenta.", "Ligero es mejor."),
    ("Freno una vez por vuelta.", "Hoy, dos. Bien conducido.", "Una por vuelta. ¿Ves?"),
    ("Pierde aceite. Y aun así gana.", "Ahora gotea en tu garaje.", "Cuidado con el aceite."),
    ("Suave es rápido. Mira.", "Eso fue suave. Aquí tienes las llaves.", "Suave. Siempre."),
    ("Ocho cilindros y ningún plan.", "La próxima vez traigo un plan.", "¿Quién necesita un plan?"),
    ("Aprendí en grava. Esto es fácil.", "La próxima, en grava.", "El asfalto es fácil."),
    ("Tú, las curvas. Yo, el resto.", "El resto también es tuyo.", "Buenas curvas, eso sí."),
    ("Este motor lo monté yo.", "Cambia el aceite cada 3.000 km.", "Buen motor. Lo monté yo."),
    ("Aquí nadie me ha adelantado.", "Ahora sí.", "Sigue sin hacerlo nadie."),
    ("Me oirás en la salida. Luego, ya no.", "Te oí llegar.", "¿Hay silencio ahí atrás?"),
    ("Una vuelta lo decide.", "Una vuelta. La decidiste tú.", "Una vuelta bastó."),
],
"pt-br": [
    ("Minha avó me ensinou neste carro.", "A vovó vai rir. É seu.", "A vovó manda um oi."),
    ("Um carro leve. O resto não importa.", "Certo. O resto também importa.", "Leve é melhor."),
    ("Eu freio uma vez por volta.", "Hoje foram duas. Boa corrida.", "Uma por volta. Viu?"),
    ("Vaza óleo. E ainda ganha.", "Agora vaza na sua garagem.", "Cuidado com o óleo."),
    ("Suave é rápido. Olhe.", "Isso foi suave. Aqui estão as chaves.", "Suave. Sempre."),
    ("Oito cilindros e nenhum plano.", "Na próxima eu trago um plano.", "Quem precisa de plano?"),
    ("Aprendi na terra. Isto é fácil.", "Na próxima, na terra.", "Asfalto é fácil."),
    ("Você fica com as curvas. Eu, com o resto.", "O resto também é seu.", "Mas belas curvas."),
    ("Eu mesma montei este motor.", "Troque o óleo a cada 3.000 km.", "Bom motor. Eu que montei."),
    ("Ninguém me passou aqui.", "Agora alguém passou.", "Ainda ninguém."),
    ("Você vai me ouvir na largada. Depois, não.", "Ouvi você chegando.", "Silêncio aí atrás?"),
    ("Uma volta decide.", "Uma volta. Você decidiu.", "Uma volta bastou."),
],
"fr": [
    ("Mamie m'a appris à conduire avec elle.", "Mamie va rire. Elle est à toi.", "Mamie te salue."),
    ("Une voiture légère. Le reste, on s'en passe.", "D'accord. Le reste compte aussi.", "Léger, c'est mieux."),
    ("Je freine une fois par tour.", "Deux fois, aujourd'hui. Bien joué.", "Une fois par tour. Tu vois ?"),
    ("Elle perd de l'huile. Elle gagne quand même.", "Maintenant, elle fuit chez toi.", "Attention à l'huile."),
    ("Souple, c'est rapide. Regarde.", "Bien souple. Voici les clés.", "Souple. À chaque fois."),
    ("Huit cylindres et aucun plan.", "La prochaine fois, j'aurai un plan.", "Un plan ? Pour quoi faire ?"),
    ("J'ai appris sur gravier. Ici, c'est facile.", "La prochaine fois, sur gravier.", "L'asphalte, c'est facile."),
    ("À toi les virages. À moi le reste.", "Le reste est à toi aussi.", "Jolis virages, quand même."),
    ("Ce moteur, je l'ai monté moi-même.", "Vidange tous les 3 000 km.", "Bon moteur. C'est le mien."),
    ("Personne ne m'a doublé ici.", "Maintenant, si.", "Toujours personne."),
    ("Tu m'entendras au départ. Ensuite, plus.", "Je t'ai entendu venir.", "C'est calme, derrière ?"),
    ("Un tour, et c'est décidé.", "Un tour. Tu as décidé.", "Un tour a suffi."),
],
"it": [
    ("La nonna mi ha insegnato con questa.", "La nonna riderà. È tua.", "Saluti dalla nonna."),
    ("Un'auto leggera. Il resto non conta.", "Va bene. Conta anche il resto.", "Leggera è meglio."),
    ("Freno una volta al giro.", "Oggi due. Bella guida.", "Una al giro. Visto?"),
    ("Perde olio. Vince lo stesso.", "Ora gocciola nel tuo garage.", "Attento all'olio."),
    ("Dolce è veloce. Guarda.", "Che dolcezza. Ecco le chiavi.", "Dolce. Ogni volta."),
    ("Otto cilindri e nessun piano.", "La prossima volta porto un piano.", "A che serve un piano?"),
    ("Ho imparato sullo sterrato. Qui è facile.", "La prossima sullo sterrato.", "L'asfalto è facile."),
    ("A te le curve. A me il resto.", "Anche il resto è tuo.", "Belle curve, però."),
    ("Questo motore l'ho montato io.", "Cambia l'olio ogni 3.000 km.", "Buon motore. L'ho montato io."),
    ("Qui non mi ha mai superato nessuno.", "Adesso sì.", "Ancora nessuno."),
    ("Mi sentirai al via. Poi più.", "Ti ho sentito arrivare.", "Silenzio, là dietro?"),
    ("Decide un giro.", "Un giro. Hai deciso tu.", "È bastato un giro."),
],
"de": [
    ("Mit dem hier habe ich bei Oma fahren gelernt.", "Oma wird lachen. Nimm ihn.", "Schöne Grüße von Oma."),
    ("Ein leichtes Auto. Mehr braucht es nicht.", "Gut. Es braucht doch mehr.", "Leicht gewinnt."),
    ("Ich bremse einmal pro Runde.", "Heute zweimal. Gut gefahren.", "Einmal pro Runde. Siehst du?"),
    ("Er verliert Öl. Er gewinnt trotzdem.", "Jetzt tropft er bei dir.", "Achtung, Öl."),
    ("Sauber ist schnell. Schau zu.", "Das war sauber. Hier sind die Schlüssel.", "Sauber. Jedes Mal."),
    ("Acht Zylinder und kein Plan.", "Nächstes Mal mit Plan.", "Wer braucht einen Plan?"),
    ("Ich habe auf Schotter gelernt. Das hier ist leicht.", "Nächstes Mal auf Schotter.", "Asphalt ist leicht."),
    ("Du nimmst die Kurven. Ich den Rest.", "Den Rest hast du auch.", "Schöne Kurven, immerhin."),
    ("Den Motor habe ich selbst gebaut.", "Alle 3.000 km das Öl wechseln.", "Guter Motor. Selbst gebaut."),
    ("Hier hat mich noch niemand überholt.", "Jetzt schon.", "Immer noch niemand."),
    ("Beim Start hörst du mich. Danach nicht mehr.", "Ich habe dich kommen hören.", "Ruhig da hinten?"),
    ("Eine Runde entscheidet.", "Eine Runde. Du hast entschieden.", "Eine Runde hat gereicht."),
],
"ru": [
    ("На этой машине меня учила бабушка.", "Бабушка посмеётся. Забирай.", "Привет от бабушки."),
    ("Лёгкая машина. Остальное неважно.", "Ладно. Остальное тоже важно.", "Лёгкость решает."),
    ("Торможу один раз за круг.", "Сегодня дважды. Отличная езда.", "Один раз за круг. Видишь?"),
    ("Она течёт маслом. И всё равно побеждает.", "Теперь она течёт у тебя.", "Осторожно, масло."),
    ("Плавно — значит быстро. Смотри.", "Вот это плавно. Держи ключи.", "Плавно. Каждый раз."),
    ("Восемь цилиндров и никакого плана.", "В следующий раз возьму план.", "Кому нужен план?"),
    ("Моя школа — гравий. Здесь легко.", "В следующий раз на гравии.", "Асфальт — это легко."),
    ("Тебе повороты. Мне всё остальное.", "Остальное тоже твоё.", "Но повороты хороши."),
    ("Этот мотор — моя работа.", "Меняй масло каждые 3000 км.", "Хороший мотор. Моя работа."),
    ("Здесь меня ещё никто не обгонял.", "Теперь обогнали.", "По-прежнему никто."),
    ("На старте ты меня услышишь. Потом нет.", "Слышу, ты уже рядом.", "Тихо там, сзади?"),
    ("Всё решит один круг.", "Один круг. Решение за тобой.", "Одного круга хватило."),
],
}

# The run with one car: before a race, after a win, after the last win, after anything else. {0} the race, {1} how many there are.
RUN = {
    "en": ("Race {0} of {1}", "{0} of {1} won", "All {1} won", "The run starts over"),
    "zh": ("第 {0} 场，共 {1} 场", "已赢 {0} / {1} 场", "{1} 场全胜", "连战重新开始"),
    "es": ("Carrera {0} de {1}", "{0} de {1} ganadas", "Las {1} ganadas", "La racha vuelve a empezar"),
    "pt-br": ("Corrida {0} de {1}", "{0} de {1} vencidas", "Todas as {1} vencidas", "A sequência recomeça"),
    "fr": ("Course {0} sur {1}", "{0} sur {1} gagnées", "Les {1} gagnées", "La série recommence"),
    "it": ("Gara {0} di {1}", "{0} di {1} vinte", "Tutte e {1} vinte", "La serie ricomincia"),
    "de": ("Rennen {0} von {1}", "{0} von {1} gewonnen", "Alle {1} gewonnen", "Die Serie beginnt von vorn"),
    "ru": ("Гонка {0} из {1}", "Побед: {0} из {1}", "Победы во всех {1}", "Серия начинается сначала"),
}
