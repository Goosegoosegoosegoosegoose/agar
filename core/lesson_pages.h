// The words of the theory pages. Only lessons.c includes this.
//
// {R} {m3} {P5}   the notes that far from the example's root      {=P5}  the interval's shape on the grid
// {maj} {min}     the major and the minor key with these notes    {maj4} {min6}  their 4th and 6th note
// {maj:V7}        a chord of theirs. own: the example's own key    {key} {sig} {next}  the chosen key, its signature, its neighbor
//
// Short plain sentences. A second list of examples is for minor keys, where they differ.

// The hue is a topic: intervals, scales, chords, soloing, rhythm. The game of the same hue practices it.
static const agar_chapter CHAPTERS[] = {
    {"Steps and intervals", 9, 0, 8}, {"Scales", 2, 8, 5}, {"Keys", 3, 13, 8}, {"Chords", 14, 21, 5},
    {"Chords of a key", 12, 26, 4}, {"Progressions", 12, 30, 5}, {"Soloing", 10, 35, 7}, {"Rhythm", 5, 42, 8},
    {"The rhythm paper", 8, 50, 8}, {"Notes and the staff", 0, 58, 6}};

static const page PAGES[] = {
// ---------------------------------------------------------------- Steps and intervals
{"Steps", "Half and whole steps",
 "A half step is the smallest distance between two notes. Here it is one key to the right. A whole step is two half steps.", {
    {"Half step", "{R} to {m2}. The next key.", NOTES, HERE, "R m2 R"},
    {"Whole step", "{R} to {M2}. One key lies in between.", NOTES, HERE, "R M2 R"},
    {"Between the naturals", "E to F and B to C are half steps. All other neighbors in the alphabet are a whole step apart.", NOTES, HERE, "@E R m2 P5 P5.m2"}}, {{0}}, NULL},
{"Intervals", "What an interval is",
 "The distance between two notes. Count the letters for its number: {R} to {P5} is five letters, a 5th. Count the half steps for its kind.", {
    {"One shape everywhere", "A perfect 5th is always {=P5}. From any note, in any key.", NOTES, HERE, "R P5 M2 M2.P5 P4 P4.P5"},
    {"Straight up", "1 row up is 5 half steps, a perfect 4th. 2 rows up is 10, a minor 7th.", NOTES, HERE, "R P4 m7"}}, {{0}}, NULL},
{"2nds", "Seconds",
 "Neighbors in a scale. Melodies mostly move in 2nds.", {
    {"Minor 2nd, m2", "{R} to {m2}, 1 half step. Shape: {=m2}. Sound: two notes that rub. Job: leans into its neighbor.", NOTES, HERE, "R m2 R+m2"},
    {"Major 2nd, M2", "{R} to {M2}, 2 half steps. Shape: {=M2}. Sound: open, on its way. Job: the usual step of a scale.", NOTES, HERE, "R M2 R+M2"}}, {{0}}, NULL},
{"3rds", "Thirds",
 "The 3rd decides between minor and major. One key to the side makes the difference.", {
    {"Minor 3rd, m3", "{R} to {m3}, 3 half steps. Shape: {=m3}. Sound: dark, soft. Job: makes a chord or a scale minor.", NOTES, HERE, "R m3 R+m3"},
    {"Major 3rd, M3", "{R} to {M3}, 4 half steps. Shape: {=M3}. Sound: bright, sweet. Job: makes a chord or a scale major.", NOTES, HERE, "R M3 R+M3"},
    {"Side by side", "{m3}, then {M3}, over the same {R}. Listen for dark and bright.", NOTES, HERE, "R+m3 R+M3 R+m3 R+M3"}}, {{0}}, NULL},
{"4th 5th", "Fourth and fifth",
 "The two perfect intervals. Major and minor both have them.", {
    {"Perfect 4th, P4", "{R} to {P4}, 5 half steps. Shape: {=P4}. Sound: open, a little unsettled. Job: the jump from the 5th note up to the root.", NOTES, HERE, "R P4 R+P4"},
    {"Perfect 5th, P5", "{R} to {P5}, 7 half steps. Shape: {=P5}. Sound: empty and strong. Job: the frame of most chords.", NOTES, HERE, "R P5 R+P5"},
    {"One inside the other", "{R} up to {P5} is a 5th. {P5} up to the next {R} is a 4th.", NOTES, HERE, "R P5 P8"}}, {{0}}, NULL},
{"Tritone", "The tritone",
 "6 half steps, half an octave. It is restless and wants to move to its neighbors.", {
    {"Augmented 4th, A4", "{R} to {A4}. Shape: {=A4}. It counts four letters, so it is a 4th.", NOTES, HERE, "R A4 R+A4"},
    {"Diminished 5th, d5", "{R} to {d5}. The same shape and sound. It counts five letters, so it is a 5th.", NOTES, HERE, "R d5 R+d5"},
    {"Where it wants to go", "Play {P4} and {M7} together. {M7} moves up to {R}, {P4} moves down to {M3}. Now it rests.", NOTES, HERE, "P4+M7 M3+P8*"}}, {
    {"Augmented 4th, A4", "{R} to {A4}. Shape: {=A4}. It counts four letters, so it is a 4th.", NOTES, HERE, "R A4 R+A4"},
    {"Diminished 5th, d5", "{R} to {d5}. The same shape and sound. It counts five letters, so it is a 5th.", NOTES, HERE, "R d5 R+d5"},
    {"Where it wants to go", "Play {P4} and {M7} together. {M7} moves up to {R}, {P4} moves down to {m3}. Now it rests.", NOTES, HERE, "P4+M7 m3+P8*"}}, NULL},
{"6ths 7ths", "Sixths and sevenths",
 "The wide ones. A 6th sounds full. A 7th wants to go on.", {
    {"Minor 6th, m6", "{R} to {m6}, 8 half steps. Shape: {=m6}. Sound: dark, reaching. Job: in minor it leans down on the 5th.", NOTES, HERE, "R m6 R+m6"},
    {"Major 6th, M6", "{R} to {M6}, 9 half steps. Shape: {=M6}. Sound: warm, open. Job: the top note of major pentatonic.", NOTES, HERE, "R M6 R+M6"},
    {"Minor 7th, m7", "{R} to {m7}, 10 half steps. Shape: {=m7}. Sound: bluesy, unfinished. Job: makes a chord want to move on.", NOTES, HERE, "R m7 R+m7"},
    {"Major 7th, M7", "{R} to {M7}, 11 half steps. Shape: {=M7}. Sound: sharp, almost there. Job: pulls up to the root.", NOTES, HERE, "R M7 R+M7"}}, {{0}}, NULL},
{"Octave", "The octave, and upside down",
 "After 12 half steps the letters start again: the same note, higher.", {
    {"Octave, P8", "{R} to the next {R}. Shape: {=P8}. Sound: one note, twice. Job: where a scale closes.", NOTES, HERE, "R P8 R+P8"},
    {"Upside down", "Put the lower note on top, and a 3rd becomes a 6th. The two numbers add up to 9. Major turns into minor, minor into major.", NOTES, HERE, "R+M3 M3+P8"},
    {"Perfect stays perfect", "A 5th turned over is a 4th.", NOTES, HERE, "R+P5 P5+P8"}}, {{0}}, NULL},

// ---------------------------------------------------------------- Scales
{"Major 5", "Major pentascale",
 "The first five notes of a major scale. The steps: whole, whole, half, whole.", {
    {"Up and down", "{R} {M2} {M3} {P4} {P5}. The small name on a key is its interval from the root.", SCALE, HERE, "5 major"},
    {"The half step", "It lies between {M3} and {P4}. The other steps are whole.", NOTES, HERE, "M3 P4 M3"}}, {{0}}, NULL},
{"Minor 5", "Minor pentascale",
 "The first five notes of a minor scale. The steps: whole, half, whole, whole.", {
    {"Up and down", "{R} {M2} {m3} {P4} {P5}.", SCALE, HERE, "5 minor"},
    {"Major, then minor", "Only the 3rd moves: {M3} in major, {m3} in minor.", NOTES, HERE, "R M2 M3 P4 P5 R M2 m3 P4 P5"}}, {{0}}, NULL},
{"Major", "The major scale",
 "The pentascale and three more notes. The steps: whole, whole, half, whole, whole, whole, half.", {
    {"Up and down", "{R} {M2} {M3} {P4} {P5} {M6} {M7} {R}. The half steps are {M3} to {P4} and {M7} to {R}.", SCALE, HERE, "8 major"},
    {"Two equal halves", "{R} {M2} {M3} {P4}, then {P5} {M6} {M7} {R}. The same shape twice: whole, whole, half.", NOTES, HERE, "R M2 M3 P4 P5 P5.M2 P5.M3 P5.P4*"}}, {{0}}, NULL},
{"Minor", "The minor scale",
 "The natural one. The steps: whole, half, whole, whole, half, whole, whole.", {
    {"Up and down", "{R} {M2} {m3} {P4} {P5} {m6} {m7} {R}. The half steps are {M2} to {m3} and {P5} to {m6}.", SCALE, HERE, "8 minor"},
    {"What major has instead", "The 3rd, 6th and 7th are a half step higher in major: {M3} for {m3}, {M6} for {m6}, {M7} for {m7}.", NOTES, HERE, "m3 M3 m6 M6 m7 M7"}}, {{0}}, NULL},
{"Names", "The names of the notes",
 "Each note of a scale has a name for its job. The names are the same in every key.", {
    {"1 Tonic", "{maj1}. Home. Everything comes back here.", NOTES, MAJ, "R P5 R*"},
    {"2 Supertonic", "{maj2}. One step above home.", NOTES, MAJ, "R M2 R"},
    {"3 Mediant", "{maj3}. Halfway to the dominant. It makes the scale major.", NOTES, MAJ, "R M3 P5"},
    {"4 Subdominant", "{maj4}. As far below home as the dominant is above it. Leads away.", NOTES, MAJ, "R P4 R"},
    {"5 Dominant", "{maj5}. The strongest partner of home, and it pulls back to it.", NOTES, MAJ, "R P5 R"},
    {"6 Submediant", "{maj6}. Home of the relative minor.", NOTES, MAJ, "R M6 R"},
    {"7 Leading tone", "{maj7}. A half step under home. It pulls up.", NOTES, MAJ, "R M7 P8*"}}, {
    {"1 Tonic", "{min1}. Home. Everything comes back here.", NOTES, MIN, "R P5 R*"},
    {"2 Supertonic", "{min2}. One step above home.", NOTES, MIN, "R M2 R"},
    {"3 Mediant", "{min3}. Halfway to the dominant. It makes the scale minor.", NOTES, MIN, "R m3 P5"},
    {"4 Subdominant", "{min4}. As far below home as the dominant is above it. Leads away.", NOTES, MIN, "R P4 R"},
    {"5 Dominant", "{min5}. The strongest partner of home, and it pulls back to it.", NOTES, MIN, "R P5 R"},
    {"6 Submediant", "{min6}. A half step above the dominant. It leans down on it.", NOTES, MIN, "R m6 P5"},
    {"7 Subtonic", "{min7}. A whole step under home, so it pulls less.", NOTES, MIN, "R m7 P8*"},
    {"Raised: leading tone", "{M7}. A half step under home. Now it pulls up.", NOTES, MIN, "R M7 P8*"}}, NULL},

// ---------------------------------------------------------------- Keys
{"Key", "What a key is",
 "A home note and the scale around it. In {key} home is {R}.", {
    {"Away from home", "Stop on {M2}, and it hangs in the air.", NOTES, HERE, "P5 P4 M3 M2*"},
    {"Back home", "Go on to {R}, and it rests.", NOTES, HERE, "P5 P4 M3 M2 R*"}}, {
    {"Away from home", "Stop on {M2}, and it hangs in the air.", NOTES, HERE, "P5 P4 m3 M2*"},
    {"Back home", "Go on to {R}, and it rests.", NOTES, HERE, "P5 P4 m3 M2 R*"}}, NULL},
{"Signature", "Key signatures",
 "The sharps or flats at the start of the staff. They count for the whole piece.", {
    {"Your key", "{key} has {sig}.", SIGNS, HERE, "key"},
    {"A sharp", "One key to the right. F becomes F#.", NOTES, HERE, "@F R A1"},
    {"A flat", "One key to the left. B becomes Bb.", NOTES, HERE, "@B R -A1"}}, {{0}}, NULL},
{"Read it", "Read a signature",
 "It tells you the major key at a glance.", {
    {"Sharps", "Take the last one and go up a half step. {s.list}: the last is {s.last}, so it is {s.key}.", SIGNS, HERE, "sharps"},
    {"Flats", "Take the second to last. {f.list}: that is {f.pick}, so it is {f.key}.", SIGNS, HERE, "flats"},
    {"None, or one flat", "No sharps or flats is C major. One flat is F major.", NOTES, HERE, "@C R P4"},
    {"The minor key", "The same signature also fits a minor key. It is 3 half steps lower: {maj} and {min}.", NOTES, MAJ, "R -m3*"}}, {{0}}, NULL},
{"Order", "Order of sharps and flats",
 "They always come in the same order, so you know which ones a key has from how many.", {
    {"Sharps", "F# C# G# D# A# E# B#. Each is a 5th above the one before. Here: up and right, then straight down.", SIGNS, HERE, "all sharps"},
    {"Flats", "Bb Eb Ab Db Gb Cb Fb. The same list backwards. Each is a 4th above the one before.", SIGNS, HERE, "all flats"}}, {{0}}, NULL},
{"Circle", "The circle of fifths",
 "All 12 keys in a ring. A step clockwise is a 5th up: one sharp more, or one flat less. A step the other way is a 4th up: one flat more, or one sharp less.", {
    {"Neighbors", "{maj} and {next} share six notes. Only {maj4} changes, to {A4}.", SCALE, MAJ, "up major, up major@P5"},
    {"Once around", "Twelve 5ths up, and you are back on {maj1}. Here some of them go down a 4th, which is the same note.", CIRCLE, MAJ, ""}}, {{0}}, NULL},
{"Relative", "Relative minor",
 "Every major key shares its notes with one minor key. Its home is the 6th note, 3 half steps below.", {
    {"{maj}", "{maj1} {maj2} {maj3} {maj4} {maj5} {maj6} {maj7}.", SCALE, MAJ, "8 major"},
    {"{min}", "The same notes, another home: {min1} {min2} {min3} {min4} {min5} {min6} {min7}.", SCALE, MIN, "8 minor"}}, {{0}}, NULL},
{"Parallel", "Parallel minor",
 "The same home, other notes. The 3rd, the 6th and the 7th go down a half step.", {
    {"{R} major", "{R} {M2} {M3} {P4} {P5} {M6} {M7}.", SCALE, HERE, "8 major"},
    {"{R} minor", "{R} {M2} {m3} {P4} {P5} {m6} {m7}.", SCALE, HERE, "8 minor"}}, {{0}}, NULL},
{"3 minors", "Three minor scales",
 "They differ in the 6th and the 7th note.", {
    {"Natural", "{R} {M2} {m3} {P4} {P5} {m6} {m7}. The notes of the key signature.", SCALE, MIN, "8 minor"},
    {"Harmonic", "The 7th goes up to {M7}, a half step under {R}. Used to build chords.", SCALE, MIN, "8 harmonic minor"},
    {"Melodic", "Going up, the 6th and 7th are {M6} and {M7}. Going down it is natural again. Used for melodies.", SCALE, MIN, "up melodic minor, down minor"}}, {{0}}, NULL},

// ---------------------------------------------------------------- Chords
{"Triads", "Triads",
 "Three notes: root, 3rd and 5th. Every other note of a scale. In chords the lights show each note's job: root yellow, 3rd pink, 5th light blue, 7th green.", {
    {"Major", "{R} {M3} {P5}. A major 3rd, then a minor 3rd. Bright.", CHORDS, HERE, "~R:maj"},
    {"Minor", "{R} {m3} {P5}. A minor 3rd, then a major 3rd. Dark.", CHORDS, HERE, "~R:min"},
    {"The shape moves", "Keep your hand as it is and start on another note. It is the same kind of chord.", CHORDS, HERE, "R:maj M2:maj P4:maj R:maj"}}, {{0}}, NULL},
{"Dim, Aug", "Dim and aug chords",
 "Diminished and augmented: change the 5th, and the chord can't rest any more.", {
    {"Diminished", "{R} {m3} {d5}. Two minor 3rds. Tight, it wants to move.", CHORDS, HERE, "~R:dim"},
    {"Augmented", "{R} {M3} {A5}. Two major 3rds. It floats. Here it is a straight diagonal line.", CHORDS, HERE, "~R:aug"}}, {{0}}, NULL},
{"Inversions", "Inversions",
 "The same three notes with another one at the bottom. They let you change chords in small steps.", {
    {"Root position", "{R} is at the bottom: {R} {M3} {P5}.", CHORDS, HERE, "~R:maj"},
    {"1st inversion", "The root goes on top: {M3} {P5} {R}.", CHORDS, HERE, "~R:maj/1"},
    {"2nd inversion", "The 3rd goes on top as well: {P5} {R} {M3}.", CHORDS, HERE, "~R:maj/2"},
    {"Small steps", "{maj:I}, {maj:IV}, {maj:V}, {maj:I}. Turned over, the hand hardly moves.", CHORDS, MAJ, "I IV/2 V/1 I"}}, {
    {"Root position", "{R} is at the bottom: {R} {m3} {P5}.", CHORDS, HERE, "~R:min"},
    {"1st inversion", "The root goes on top: {m3} {P5} {R}.", CHORDS, HERE, "~R:min/1"},
    {"2nd inversion", "The 3rd goes on top as well: {P5} {R} {m3}.", CHORDS, HERE, "~R:min/2"},
    {"Small steps", "{min:i}, {min:iv}, {min:V}, {min:i}. Turned over, the hand hardly moves.", CHORDS, MIN, "i iv/2 V/1 i"}}, NULL},
{"7ths", "7th chords",
 "One more 3rd on top of a triad. Four notes: root, 3rd, 5th and 7th.", {
    {"Major 7th", "{R} {M3} {P5} {M7}. Written {R}maj7. Soft.", CHORDS, HERE, "~R:maj7"},
    {"Dominant 7th", "{R} {M3} {P5} {m7}. Written {R}7. It wants to move on.", CHORDS, HERE, "~R:7"},
    {"Minor 7th", "{R} {m3} {P5} {m7}. Written {R}m7. Mellow.", CHORDS, HERE, "~R:m7"},
    {"Half diminished", "{R} {m3} {d5} {m7}. Written {R}m7b5. Tense.", CHORDS, HERE, "~R:m7b5"},
    {"Diminished 7th", "{R} {m3} {d5} {d7}. Written {R}dim7. All minor 3rds, so any of its notes can be the root.", CHORDS, HERE, "~R:dim7"}}, {{0}}, NULL},
{"No 3rd", "Chords without a 3rd",
 "Without a 3rd a chord is neither major nor minor.", {
    {"Power chord", "{R} and {P5}. Written {R}5. It fits over major and over minor.", CHORDS, HERE, "~R:5"},
    {"Sus4", "{R} {P4} {P5}. The 4th wants to fall to the 3rd, {M3}.", CHORDS, HERE, "R:sus4 R:maj"},
    {"Sus2", "{R} {M2} {P5}. Open and calm.", CHORDS, HERE, "~R:sus2"}}, {
    {"Power chord", "{R} and {P5}. Written {R}5. It fits over major and over minor.", CHORDS, HERE, "~R:5"},
    {"Sus4", "{R} {P4} {P5}. The 4th wants to fall to the 3rd, {m3}.", CHORDS, HERE, "R:sus4 R:min"},
    {"Sus2", "{R} {M2} {P5}. Open and calm.", CHORDS, HERE, "~R:sus2"}}, NULL},

// ---------------------------------------------------------------- Chords of a key
{"7 chords", "The seven chords",
 "Build a triad on each note of a key, with only its own notes. Big numerals are major chords, small ones minor. \u00B0 is diminished.", {
    {"{maj}", "I {maj:I}, ii {maj:ii}, iii {maj:iii}, IV {maj:IV}, V {maj:V}, vi {maj:vi}, vii\u00B0 {maj:vii\u00B0}. Major are I, IV and V.", CHORDS, MAJ, "I ii iii IV V vi vii\u00B0 I'"},
    {"{min}", "i {min:i}, ii\u00B0 {min:ii\u00B0}, III {min:III}, iv {min:iv}, v {min:v}, VI {min:VI}, VII {min:VII}. The same chords, counted from another home.", CHORDS, MIN, "i ii\u00B0 III iv v VI VII i'"}}, {{0}}, NULL},
{"Functions", "Home, away, back",
 "A chord does one of three jobs in its key: tonic, subdominant or dominant.", {
    {"Tonic: home", "{maj:I}. {maj:vi} and {maj:iii} can stand in for it.", CHORDS, MAJ, "I vi iii"},
    {"Subdominant: away", "{maj:IV} and {maj:ii}. They leave home.", CHORDS, MAJ, "I IV ii"},
    {"Dominant: back", "{maj:V} and {maj:vii\u00B0}. They want to go home.", CHORDS, MAJ, "V vii\u00B0 I'"},
    {"The round trip", "Home, away, back, home: {maj:I} {maj:IV} {maj:V} {maj:I}.", CHORDS, MAJ, "I IV V I"}}, {
    {"Tonic: home", "{min:i}. {min:VI} and {min:III} can stand in for it.", CHORDS, MIN, "i VI III"},
    {"Subdominant: away", "{min:iv} and {min:ii\u00B0}. They leave home.", CHORDS, MIN, "i iv ii\u00B0"},
    {"Dominant: back", "{min:V} and {min:vii\u00B0}, both with the raised 7th. They want to go home.", CHORDS, MIN, "V vii\u00B0 i'"},
    {"The round trip", "Home, away, back, home: {min:i} {min:iv} {min:V} {min:i}.", CHORDS, MIN, "i iv V i"}}, NULL},
{"V to I", "Why V goes to I",
 "V has the leading tone in it, a half step under home: {maj7} wants to go up to {maj1}. With its 7th, {maj:V7} also has {maj4}, which wants to go down to {maj3}.", {
    {"The two that pull", "{M7} up to {R}, {P4} down to {M3}. Each moves a half step.", NOTES, MAJ, "P4+M7 M3+P8*"},
    {"V7 to I", "{maj:V7}, then {maj:I}. It pulls, then it rests.", CHORDS, MAJ, "V7 I"},
    {"The roots", "{maj5} up to {maj1} is a 4th: straight up.", NOTES, MAJ, "P5 P8*"}}, {
    {"The two that pull", "{M7} up to {R}, a half step. {P4} down to {m3}, a whole step.", NOTES, MIN, "P4+M7 m3+P8*"},
    {"V7 to i", "{min:V7}, then {min:i}. It pulls, then it rests.", CHORDS, MIN, "V7 i"},
    {"v or V", "{min:v} has {min7} in it and pulls little. {min:V} has {M7} and pulls.", CHORDS, MIN, "v i V i"}},
 "In minor the 7th note, {min7}, is a whole step under home. Raise it, and the chord v becomes V: {min:v} becomes {min:V}. Now it has a leading tone, and it pulls."},
{"Cadences", "Cadences",
 "How a phrase ends. Like punctuation.", {
    {"Authentic: V I", "A full stop. {maj:V} to {maj:I}.", CHORDS, MAJ, "IV V I"},
    {"Half: ends on V", "A comma. It hangs on {maj:V}.", CHORDS, MAJ, "I IV V"},
    {"Plagal: IV I", "A soft ending, like an amen. {maj:IV} to {maj:I}.", CHORDS, MAJ, "I IV I"},
    {"Deceptive: V vi", "A surprise. You expect {maj:I} and get {maj:vi}.", CHORDS, MAJ, "IV V vi"}}, {
    {"Authentic: V i", "A full stop. {min:V} to {min:i}.", CHORDS, MIN, "iv V i"},
    {"Half: ends on V", "A comma. It hangs on {min:V}.", CHORDS, MIN, "i iv V"},
    {"Plagal: iv i", "A soft ending, like an amen. {min:iv} to {min:i}.", CHORDS, MIN, "i iv i"},
    {"Deceptive: V VI", "A surprise. You expect {min:i} and get {min:VI}.", CHORDS, MIN, "iv V VI"}}, NULL},

// ---------------------------------------------------------------- Progressions
{"Numerals", "Why numerals",
 "Numerals say which chords, not which key. Learn the shape once, then move your hand.", {
    {"In {maj}", "I IV V I is {maj:I} {maj:IV} {maj:V} {maj:I}.", CHORDS, MAJ, "I IV V I"},
    {"In {next}", "The same numerals one step around the circle: {own:I} {own:IV} {own:V} {own:I}.", CHORDS, NEXT, "I IV V I"}}, {{0}}, NULL},
{"In major", "Progressions in major",
 "A progression is a few chords in a row. These are everywhere. All in {maj}.", {
    {"I IV V I", "{maj:I} {maj:IV} {maj:V} {maj:I}. Home, away, back, home.", CHORDS, MAJ, "I IV V I"},
    {"I V vi IV", "{maj:I} {maj:V} {maj:vi} {maj:IV}. A great many pop songs.", CHORDS, MAJ, "I V vi IV"},
    {"I vi IV V", "{maj:I} {maj:vi} {maj:IV} {maj:V}. The sound of the 1950s.", CHORDS, MAJ, "I vi IV V"},
    {"I V vi iii IV I IV V", "Eight chords, known from Pachelbel's canon.", CHORDS, MAJ, "I V vi iii IV I IV V"}}, {{0}}, NULL},
{"In minor", "Progressions in minor",
 "All in {min}.", {
    {"i iv V i", "{min:i} {min:iv} {min:V} {min:i}. V is major, so that it pulls.", CHORDS, MIN, "i iv V i"},
    {"i VI III VII", "{min:i} {min:VI} {min:III} {min:VII}. The loop I V vi IV of {maj}, begun on its minor chord.", CHORDS, MIN, "i VI III VII"},
    {"i VII VI V", "{min:i} {min:VII} {min:VI} {min:V}. Walks down, as in flamenco.", CHORDS, MIN, "i' VII VI V"},
    {"i VII VI VII", "{min:i} {min:VII} {min:VI} {min:VII}. Down and back up. Common in rock.", CHORDS, MIN, "i' VII VI VII"}}, {{0}}, NULL},
{"ii V I", "ii V I",
 "The heart of jazz. Each root is a 4th above the one before, so here the roots climb straight up.", {
    {"In {maj}", "{maj:ii7} {maj:V7} {maj:Imaj7}. Away, back, home.", CHORDS, MAJ, "ii7 V7 Imaj7'"},
    {"In {min}", "{min:ii\u00F8" "7} {min:V7} {min:i7}.", CHORDS, MIN, "ii\u00F8" "7 V7 i7'"},
    {"Only 3rds and 7ths", "Two notes say it all. At each change one of them moves a half step down and the other stays.", NOTES, MAJ, "P4+P8 P4+M7 M3+M7*"}}, {{0}}, NULL},
{"12 bars", "12-bar blues",
 "Three lines of four bars, over and over. The chords are 7th chords on the 1st, 4th and 5th note.", {
    {"The blues in {R}", "{own:I7} for 4 bars. {own:IV7} for 2, {own:I7} for 2. Then {own:V7}, {own:IV7}, {own:I7}, {own:V7}.", CHORDS, HERE, "I7 I7 I7 I7 IV7 IV7 I7 I7 V7 IV7 I7 V7"},
    {"Minor blues", "{own:i7} for 4 bars. {own:iv7} for 2, {own:i7} for 2. Then {own:VI7}, {own:V7}, and {own:i7} for 2.", CHORDS, DARK, "i7 i7 i7 i7 iv7 iv7 i7 i7 VI7 V7 i7 i7"}}, {{0}}, NULL},

// ---------------------------------------------------------------- Soloing
{"Modes", "Modes",
 "Take the notes of {maj} and make another one home. Seven homes, seven modes.", {
    {"1 Ionian, on {maj1}", "The major scale itself.", SCALE, MAJ, "8 major"},
    {"2 Dorian, on {maj2}", "Minor, but light.", SCALE, MAJ, "8 Dorian@M2"},
    {"3 Phrygian, on {maj3}", "Dark, with a half step right above home.", SCALE, MAJ, "8 Phrygian@M3"},
    {"4 Lydian, on {maj4}", "Major, and floating.", SCALE, MAJ, "8 Lydian@P4"},
    {"5 Mixolydian, on {maj5}", "Major, and bluesy.", SCALE, MAJ, "8 Mixolydian@P5"},
    {"6 Aeolian, on {maj6}", "The natural minor scale.", SCALE, MAJ, "8 minor@M6"},
    {"7 Locrian, on {maj7}", "It has no perfect 5th, so it hardly feels like home.", SCALE, MAJ, "8 Locrian@M7"}}, {{0}}, NULL},
{"Bright", "Bright modes",
 "They have a major 3rd. One note is different from the major scale.", {
    {"{R} Lydian", "Major with the 4th raised to {A4}. It floats.", SCALE, HERE, "8 Lydian"},
    {"{R} Mixolydian", "Major with the 7th lowered to {m7}. Made for 7th chords.", SCALE, HERE, "8 Mixolydian"}}, {{0}}, NULL},
{"Dark", "Dark modes",
 "They have a minor 3rd. Compare them with natural minor.", {
    {"{R} Dorian", "Minor with the 6th raised to {M6}. The most common choice over minor 7th chords.", SCALE, HERE, "8 Dorian"},
    {"{R} Phrygian", "Minor with the 2nd lowered to {m2}.", SCALE, HERE, "8 Phrygian"},
    {"{R} Locrian", "Minor with the 2nd and the 5th lowered: {m2} and {d5}.", SCALE, HERE, "8 Locrian"}}, {{0}}, NULL},
{"Penta", "Pentatonic",
 "Five notes and no half steps, so nothing rubs. The easiest scale to begin a solo with.", {
    {"Major pentatonic", "{R} {M2} {M3} {P5} {M6}. Major without its 4th and 7th.", SCALE, HERE, "8 major pentatonic"},
    {"Minor pentatonic", "{R} {m3} {P4} {P5} {m7}. Minor without its 2nd and 6th.", SCALE, HERE, "8 minor pentatonic"},
    {"They are relatives", "{maj1} major pentatonic and {min1} minor pentatonic have the same notes.", SCALE, MAJ, "up major pentatonic, up minor pentatonic@M6"}}, {{0}}, NULL},
{"Blues", "The blues scale",
 "Minor pentatonic and one more, the blue note.", {
    {"Up and down", "{R} {m3} {P4} {d5} {P5} {m7}. The blue note is {d5}.", SCALE, HERE, "8 blues"},
    {"Through the blue note", "Don't stop on it. Pass it on the way to {P5} or {P4}.", NOTES, HERE, "P4 d5 P5* P5 d5 P4 m3 R*"}}, {{0}}, NULL},
{"On chords", "Scales over chords",
 "Listen to the 3rd and the 7th of the chord. A scale that has them fits.", {
    {"Over {R} major", "{R} major pentatonic, or the whole major scale.", OVER, HERE, "R:maj | 8 major pentatonic"},
    {"Over {R} minor", "{R} minor pentatonic, or Dorian.", OVER, HERE, "R:min | 8 minor pentatonic"},
    {"Over {R}7", "{R} Mixolydian. In a blues, the {R} blues scale.", OVER, HERE, "R:7 | 8 Mixolydian"},
    {"Over {R}m7b5", "{R} Locrian.", OVER, HERE, "R:m7b5 | 8 Locrian"},
    {"Over a whole progression", "If all its chords belong to {maj}, the notes of {maj} fit all the way.", CHORDS, MAJ, "I V vi IV"}}, {{0}}, NULL},
{"Targets", "Chord notes first",
 "When the chord changes, play one of its notes. Walk through other notes on the way. The game Follow the chords practices this.", {
    {"Only chord notes", "{maj:I} {maj:V} {maj:vi} {maj:IV}, each chord taken apart.", CHORDS, MAJ, "=I V vi IV"},
    {"Aim for the 3rd", "It tells best which chord it is. Here: {maj3}, {maj7}, {maj1}, {maj6}.", CHORDS, MAJ, "3I V vi IV"}}, {
    {"Only chord notes", "{min:i} {min:VI} {min:III} {min:VII}, each chord taken apart.", CHORDS, MIN, "=i VI III VII"},
    {"Aim for the 3rd", "It tells best which chord it is. Here: {min3}, {min1}, {min5}, {min2}.", CHORDS, MIN, "3i VI III VII"}}, NULL},

// ---------------------------------------------------------------- Rhythm
{"Values", "Note values",
 "Each value is half as long as the one before. A bar of 4/4 has room for one whole note, two halves, four quarters, eight eighths or sixteen sixteenths.", {
    {"Whole to sixteenth", "From top to bottom: whole, half, quarter, eighth, sixteenth. One bar of each.", RHYTHM, HERE,
        "16> s:x............... / s:x.......x....... / s:x...x...x...x... / s:x.x.x.x.x.x.x.x. / s:xxxxxxxxxxxxxxxx"},
    {"A dot", "It makes a note half as long again. A dotted quarter lasts three eighths. Here one more eighth fills it up.", RHYTHM, HERE, "32& s:x.....x.x.....x."}}, {{0}}, NULL},
{"Meter", "Meter",
 "The upper number says how many, the lower one which note is counted. Beat 1 is the strongest.", {
    {"4/4", "Four quarters. Beat 3 is the second strongest.", RHYTHM, HERE, "32& s:X...x...X...x..."},
    {"3/4", "Three quarters, a waltz. For a track: Steps 12.", RHYTHM, HERE, "36& s:X...x...x..."},
    {"6/8", "Six eighths in two groups of three. You feel two beats.", RHYTHM, HERE, "36& s:X.x.x.X.x.x."}}, {{0}}, NULL},
{"Triplets", "Triplets",
 "Three notes in the time of two.", {
    {"Two, then three", "Two eighths to a beat, then three triplets to the same beat.", RHYTHM, HERE, "16> 3:x..x..x..x.. / 3:x.x.x.x.x.x."},
    {"On a track", "Division 1/8T plays three steps to each beat.", RHYTHM, HERE, "32& t:XxxXxxXxxXxx"}}, {{0}}, NULL},
{"Swing", "Swing",
 "Of two notes, the first gets longer and the second shorter: about two to one. Like a triplet without its middle note. Fast music swings less.", {
    {"Straight eighths", "All the same length.", RHYTHM, HERE, "32& s:x.x.x.x.x.x.x.x."},
    {"Swung eighths", "Long, short, long, short.", RHYTHM, HERE, "32& t:x.xx.xx.xx.x"},
    {"On a track", "Timing +8 moves every second step to where the triplet is. Lower values swing less.", RHYTHM, HERE, "32& w:xxxxxxxxxxxxxxxx"}}, {{0}}, NULL},
{"Off beat", "Syncopation",
 "Notes where you don't expect them: between the beats. The lower row is the beat.", {
    {"Between the beats", "Every note falls halfway.", RHYTHM, HERE, "32& s:..x...x...x...x. / s:x...x...x...x..."},
    {"Son clave", "Three hits, then two. The backbone of Cuban music.", RHYTHM, HERE, "32& s:x..x..x...x.x... / s:x...x...x...x..."}}, {{0}}, NULL},
{"Poly", "Polyrhythm",
 "Two even rhythms that divide the same time differently.", {
    {"3 against 2", "They meet on the first beat only.", RHYTHM, HERE, "48& t:x...x...x... / t:x.....x....."},
    {"4 against 3", "On one track 4 Pulses, on another 3. Both with 12 Steps.", RHYTHM, HERE, "48& t:x..x..x..x.. / t:x...x...x..."},
    {"Different lengths", "A track with 16 Steps and one with 12. They drift apart and meet again after 3 bars.", RHYTHM, HERE, "48& s:X...x...x...x... / s:X..x..x..x.."}}, {{0}}, NULL},
{"Euclid", "Euclidean rhythms",
 "Spread the hits as evenly as you can over the steps. Many rhythms of the world come out. Pulses does this.", {
    {"3 over 8", "The tresillo. Steps 8, Pulses 3.", RHYTHM, HERE, "32& s:x..x..x."},
    {"5 over 8", "The cinquillo. Steps 8, Pulses 5, Rotate 6.", RHYTHM, HERE, "32& s:x.xx.xx."},
    {"5 over 16", "The bossa nova. Steps 16, Pulses 5, Rotate 6.", RHYTHM, HERE, "32& s:x..x..x...x..x.."},
    {"7 over 12", "Steps 12, Pulses 7, Rotate 5. The gaps are those of the major scale: whole, whole, half, whole, whole, whole, half.", RHYTHM, HERE, "36& s:x.x.xx.x.x.x"}}, {{0}}, NULL},
{"On a track", "Rhythm on a track",
 "What Steps, Pulses, Rotate and Division do in the sequencer.", {
    {"Steps", "How long the pattern is before it starts over. 16, then 12.", RHYTHM, HERE, "48> s:X...x...x...x... / s:X...x...x..."},
    {"Pulses", "How many hits. They spread out by themselves: 4, then 5, then 7.", RHYTHM, HERE, "16> s:x...x...x...x... / s:x...x..x..x..x.. / s:x..x.x.x..x.x.x."},
    {"Rotate", "Every hit moves to the right. 5 pulses, then the same with Rotate 2.", RHYTHM, HERE, "32> s:x...x..x..x..x.. / s:..x...x..x..x..x"},
    {"Division", "How long a step lasts. 1/16, then 1/8: twice as slow.", RHYTHM, HERE, "32> s:x..x..x. / e:x..x..x."}}, {{0}}, NULL},
// ---------------------------------------------------------------- The rhythm paper: "The Euclidean Algorithm Generates Traditional
// Musical Rhythms" by Godfried Toussaint, 2005. The window shows the paper itself on the first page, straight from the archive
// it is in (plugin/AgarReader.m). The words here are ours, the rhythms are the paper's.
{"The paper", "The full paper",
 "The Euclidean Algorithm Generates Traditional Musical Rhythms, by Godfried Toussaint, 2005. Euclid's Pulses come from it. The pages after this one tell it in short, with the rhythms to play.", {
    {"3 over 8", "3 notes over 8 steps, as even as they can be. The Cuban tresillo.", RHYTHM, HERE, "32& s:x..x..x."},
    {"7 over 16", "7 notes over 16 steps. Turned a little, it is a Brazilian samba.", RHYTHM, HERE, "32& s:x..x.x.x..x.x.x."}}, {{0}}, NULL},
{"The idea", "Spread evenly",
 "A machine for physics had to fire some pulses in a row of time slots, as evenly as possible. The recipe that was found for it makes rhythms too: a slot is a step, a pulse is a note.", {
    {"They fit", "4 notes over 16 steps. Every gap is the same: an even beat.", RHYTHM, HERE, "32& s:x...x...x...x..."},
    {"They don't", "5 notes over 16 steps. One gap has to be longer, and the rhythm gets a shape.", RHYTHM, HERE, "32& s:x..x..x..x..x..."}}, {{0}}, NULL},
{"The recipe", "How it is made",
 "Write all the notes, then all the rests. Put what is left at the end behind the groups at the front, one each. Do it again until one group or none is left at the end.", {
    {"5 over 13", "Top row: 5 notes, 8 rests. Then a rest behind each note. Then the 3 rests that are left. Then the 2 short groups behind the first two.", RHYTHM, HERE,
        "13> s:xxxxx........ / s:x.x.x.x.x.... / s:x..x..x..x.x. / s:x..x.x..x.x.."},
    {"3 over 8", "3 notes, 5 rests. Two rounds are enough.", RHYTHM, HERE, "8> s:xxx..... / s:x.x.x... / s:x..x..x."}}, {{0}}, NULL},
{"The number", "A very old recipe",
 "Euclid wrote the same recipe down for numbers, about 300 BC: take the smaller one away from the larger one, over and over. It finds the largest number that divides both. That is how often the rhythm repeats within its steps.", {
    {"6 over 16", "2 divides both, so it is 3 over 8, played twice.", RHYTHM, HERE, "32& s:x..x..x.x..x..x."},
    {"4 over 12", "4 divides both, so it is one short piece four times. The hand clapping of a flamenco fandango.", RHYTHM, HERE, "36& s:x..x..x..x.."},
    {"5 over 8", "Only 1 divides both, so nothing repeats before the end.", RHYTHM, HERE, "32& s:x.xx.xx."}}, {{0}}, NULL},
{"The circle", "One circle, many rhythms",
 "Bend the steps into a circle and start on another note. The gaps stay the same, but it feels like another rhythm. On a track, Rotate does it.", {
    {"5 over 8", "First the Cuban cinquillo, Rotate 6. Then from its second note: the Spanish tango, Rotate 4.", RHYTHM, HERE, "32> s:x.xx.xx. / s:xx.xx.x."},
    {"5 over 16", "First as the paper has it, Rotate 12. Then from the third note: the bossa nova, Rotate 6.", RHYTHM, HERE, "32> s:x..x..x..x..x... / s:x..x..x...x..x.."},
    {"7 over 16", "First as Petri makes it, Rotate 0. Then from the last note: the samba, Rotate 2.", RHYTHM, HERE, "32> s:x..x.x.x..x.x.x. / s:x.x..x.x.x..x.x."}}, {{0}}, NULL},
{"3 to 7", "Rhythms with 3 to 7 steps",
 "Short circles from many places. Set Steps, Pulses and Rotate to have them on a track.", {
    {"2 over 3", "A Cuban conga rhythm. Rotate 0.", RHYTHM, HERE, "36& s:x.x"},
    {"3 over 4", "Cumbia from Colombia, and calypso from Trinidad. Rotate 0.", RHYTHM, HERE, "32& s:x.xx"},
    {"2 over 5", "A Persian rhythm from the 13th century. Rotate 2.", RHYTHM, HERE, "40& s:x.x.."},
    {"3 over 5", "A Romanian folk dance. Rotate 0.", RHYTHM, HERE, "40& s:x.x.x"},
    {"3 over 7", "The ruchenitza, a Bulgarian dance. Rotate 4.", RHYTHM, HERE, "56& s:x.x.x.."},
    {"4 over 7", "The same dance with one more note. Rotate 0.", RHYTHM, HERE, "56& s:x.x.x.x"},
    {"5 over 7", "The nawakhat, an Arab rhythm. Rotate 0.", RHYTHM, HERE, "56& s:x.xx.xx"}}, {{0}}, NULL},
{"8 to 12", "Rhythms with 8 to 12 steps",
 "Set Steps, Pulses and Rotate to have them on a track.", {
    {"3 over 8", "The Cuban tresillo. Rotate 0.", RHYTHM, HERE, "32& s:x..x..x."},
    {"5 over 8", "The Cuban cinquillo. Rotate 6.", RHYTHM, HERE, "32& s:x.xx.xx."},
    {"7 over 8", "A frame drum rhythm of the Tuareg in Libya. Rotate 0.", RHYTHM, HERE, "32& s:x.xxxxxx"},
    {"4 over 9", "The aksak of Turkey. Rotate 6.", RHYTHM, HERE, "36& s:x.x.x.x.."},
    {"5 over 9", "The agsag samai, an Arab rhythm. Rotate 0.", RHYTHM, HERE, "36& s:x.x.x.x.x"},
    {"5 over 12", "The clapping of a Venda children's song from South Africa. Rotate 0.", RHYTHM, HERE, "36& s:x..x.x..x.x."},
    {"7 over 12", "A West African bell rhythm. Rotate 8.", RHYTHM, HERE, "36& s:x.xx.x.xx.x."}}, {{0}}, NULL},
{"16 to 24", "Rhythms with 16 to 24 steps",
 "The long ones. With 24 steps they take two rows here.", {
    {"5 over 16", "The bossa nova of Brazil. Rotate 6.", RHYTHM, HERE, "32& s:x..x..x...x..x.."},
    {"7 over 16", "The samba of Brazil. Rotate 2.", RHYTHM, HERE, "32& s:x.x..x.x.x..x.x."},
    {"9 over 16", "The cowbell of a Brazilian samba. Rotate 5.", RHYTHM, HERE, "32& s:x.x.xx.x.x.x.xx."},
    {"11 over 24", "A rhythm of the Aka in Central Africa. Rotate 10.", RHYTHM, HERE, "12> s:x.x.x.x.x.x. / s:.x.x.x.x.x.."},
    {"13 over 24", "Another rhythm of the Aka. Rotate 9.", RHYTHM, HERE, "12> s:x.x.x.x.xx.x / s:.x.x.x.x.xx."}}, {{0}}, NULL},
// ---------------------------------------------------------------- Notes and the staff. The window writes these examples on a staff (core/window.c)
{"Letters", "Seven letters",
 "Notes are called A B C D E F G, and then it starts over. The same letter is the same note, higher or lower.", {
    {"From C to C", "C D E F G A B, and C again. On a piano these are the white keys.", NOTES, HERE, "@C R M2 M3 P4 P5 M6 M7 P8"},
    {"From A to A", "The same seven notes, from A.", NOTES, HERE, "@A R M2 m3 P4 P5 m6 m7 P8"},
    {"Where the neighbors are", "E and F have no key between them, and neither have B and C. All the others have one.", NOTES, HERE, "@E R m2 P5 P5.m2"}}, {{0}}, NULL},
{"Sharps", "Sharps and flats",
 "A sharp, #, is one key higher. A flat, b, is one key lower. So the notes between the letters have two names.", {
    {"C sharp", "One key above C.", NOTES, HERE, "@C R A1 M2"},
    {"D flat", "One key below D. It is the same key as C#, with another name.", NOTES, HERE, "@C R m2 M2"},
    {"All twelve", "Every key from C to C, with sharps.", NOTES, HERE, "@C R A1 M2 M2.A1 M3 P4 A4 P5 A5 M6 M6.A1 M7 P8"},
    {"Which name to use", "In a key every letter comes once. So G major has F# and not Gb.", NOTES, HERE, "@G R M2 M3 P4 P5 M6 M7 P8"},
    {"With flats", "And F major has Bb, not A#: A is there already.", NOTES, HERE, "@F R M2 M3 P4 P5 M6 M7 P8"}}, {{0}}, NULL},
{"Same note", "The same note in other places",
 "Every note has more than one key here. That is why one shape works everywhere.", {
    {"An octave higher", "2 rows up and 2 keys right: the same letter, one octave higher.", NOTES, HERE, "@C R P8 R P8"},
    {"The very same", "1 row up and 5 keys left is not higher at all. It is the same note once more.", NOTES, HERE, "@A P4 P4 P4 P4"}}, {{0}}, NULL},
{"Staff", "The staff",
 "Five lines. A note sits on a line or between two lines, and one place higher is one letter higher. The curl of this clef goes around the line of G.", {
    {"On the lines", "From below: E G B D F.", NOTES, HERE, "@E R m3 P5 m7 m7.m3"},
    {"Between the lines", "From below: F A C E.", NOTES, HERE, "@F R M3 P5 M7"},
    {"Under the staff", "Short lines go on where it ends. Middle C has one of its own.", NOTES, HERE, "@C R M2 M3 P4 P5"}}, {{0}}, NULL},
{"Low notes", "The bass clef",
 "Low notes have a clef of their own. Its two dots are above and below the line of F.", {
    {"On the lines", "From below: G B D F A.", NOTES, HERE, "@G R M3 P5 m7 m7.M3"},
    {"Between the lines", "From below: A C E G.", NOTES, HERE, "@A R m3 P5 m7"},
    {"Where the two meet", "Middle C is one line above this staff and one line below the other one.", NOTES, HERE, "@A R M2 m3"}}, {{0}}, NULL},
{"Written", "How a rhythm is written",
 "The head and the stem tell how long a note lasts. Notes that are shorter than a beat hang together, a beam for 8ths and two for 16ths.", {
    {"Beats", "Four quarter notes fill a bar of 4/4.", RHYTHM, HERE, "32& s:x...x...x...x..."},
    {"8ths", "Two for each beat. One beam.", RHYTHM, HERE, "32& s:x.x.x.x.x.x.x.x."},
    {"16ths", "Four for each beat. Two beams.", RHYTHM, HERE, "32& s:xxxxxxxxxxxxxxxx"},
    {"A dot", "It makes a note half as long again: three 8ths, and one more to fill it up.", RHYTHM, HERE, "32& s:x.....x.x.....x."},
    {"A tie", "A note that goes on into the next beat is written as two, with a bow. Only the first one is played.", RHYTHM, HERE, "32& s:x..x..x...x.x..."}}, {{0}}, NULL},
};
