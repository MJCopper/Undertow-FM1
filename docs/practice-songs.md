# FM-1 practice songs

Thirty-six built-in fixed-pitch melody lessons use the selected sound and the FM-1's physical key LEDs. Practice retains the normal dim key backlighting (including the global DIM HI/LO setting), with the target note fully lit when KEY GUIDE is on.
Note values provide reading guidance; the player advances on the correct key press, without timing assessment.
The melodies fit the FM-1 keyboard, F3–G5. Tap HOME through TRACKS → SCOPE → PRACTICE, then press OCT+ to start.
SELECT also browses these HOME views. Browsing views
keeps playback running; starting a lesson stops it. HOME returns to this preview. Practice is not listed in the held-Home settings menu.
Inside a lesson, SELECT scrolls a four-row picker with built-in and uploaded titles together in alphabetical order (ignoring case); OCT+ confirms and OCT− cancels.

To practise reading without the target-key light, press EDIT twice to reach READING (page 2),
then turn K1 left for KEY GUIDE OFF or right for ON. OCT+ applies and saves the preference;
OCT− cancels. Guidance defaults to ON and RESET SETTINGS restores it. The on-screen NEXT letter
remains visible. The current note has a two-pixel underline beneath its note letter.
EDIT cycles Range → Reading → Practice; SELECT also switches the two edit pages. Pending changes remain
while switching edit pages. Returning to Practice with EDIT leaves the applied settings and lesson position
unchanged; use OCT+ to apply changes. The first EDIT page retains the bar range, loop and section controls.

The original lessons are Twinkle Twinkle, Mary Had a Little Lamb, Hot Cross Buns and Ode to Joy.
Twinkle Twinkle includes five sung stanzas (60 bars), and Mary Had a Little Lamb all twelve sung verses
from the six quatrains of Sarah Hale’s original poem (96 bars).
Hot Cross Buns uses the complete four-bar melody, with eight eighth notes in the counting phrase
([melody score](https://www.makingmusicfun.net/public/assets/pdf/sheet_music/hot-cross-buns-recorder.pdf)).
Ode to Joy includes all four phrases (16 bars), including the contrasting middle section.

## Complete verse forms

The traditional songs use the finite verse forms below, rather than stopping after one verse.
Each verse begins a marked section: EDIT → RANGE, K4 seeks a verse start; K1/K2 select
bars for a shorter exercise. Pickups and shortened final measures remain written separately
at each verse boundary. The notation contains the melody, not printed lyrics or accompaniment.
Single-verse songs and the complete 1929 vocal forms keep their existing lengths.

Traditional songs vary between editions. These are the selected forms, not a claim to include
every regional or improvised verse. Saints uses a four-verse practice arrangement; We Wish
You uses four caroling rounds with the existing verse–tidings–closing-verse melody.

| Song | Verses/rounds | Total written bars | Selected text/form reference |
|---|---:|---:|---|
| Twinkle Twinkle | 5 | 60 | [Five stanzas of Jane Taylor's The Star; the familiar opening couplet closes each sung stanza.](https://poets.org/poem/star/print) |
| Mary Had a Little Lamb | 12 | 96 | [All six quatrains of Sarah Hale's 1830 poem: two familiar eight-bar sung verses per quatrain.](https://en.wikisource.org/wiki/Page:Poems_For_Our_Children_(1830).djvu/12) |
| Hot Cross Buns | 1 | 4 | [One complete traditional vendor's rhyme.](https://en.wikipedia.org/wiki/Hot_Cross_Buns) |
| Ode to Joy | 1 | 16 | [One complete instrumental theme, including the contrasting middle.](https://en.wikipedia.org/wiki/Ode_to_Joy) |
| Jingle Bells | 4 | 128 | [Four original lyric verses, each followed by the familiar modern chorus.](https://en.wikipedia.org/wiki/Jingle_Bells) |
| Silent Night | 3 | 36 | [Three standard English stanzas; not all six original German stanzas.](https://hymnary.org/text/silent_night_holy_night_all_is_calm_all_is) |
| We Wish You a Merry Christmas | 4 | 100 | [Four caroling rounds: greeting, bring pudding, we like pudding, and refusal to leave. Each round uses verse, good tidings, and closing verse.](https://en.wikipedia.org/wiki/We_Wish_You_a_Merry_Christmas) |
| Deck the Halls | 3 | 48 | [Three traditional stanzas.](https://en.wikipedia.org/wiki/Deck_the_Halls) |
| Joy to the World | 4 | 76 | [Four hymn stanzas.](https://hymnary.org/text/joy_to_the_world_the_lord_is_come) |
| Happy Birthday | 1 | 9 | [One complete birthday verse.](https://www.themorgan.org/music-manuscripts-and-printed-music/113636) |
| Frere Jacques | 1 | 8 | [One complete French round; do not add arbitrary canon repetitions.](https://en.wikipedia.org/wiki/Fr%C3%A8re_Jacques) |
| London Bridge | 9 | 72 | [Nine-verse rebuilding/watchman version from The Everyday Song Book (1927).](https://whistlefolk.com/tabs/london-bridge) |
| Amazing Grace | 6 | 102 | [All six original Newton stanzas (1779), without the later ten-thousand-years substitute.](https://hymnary.org/text/amazing_grace_how_sweet_the_sound) |
| When the Saints Go Marching In | 4 | 68 | [Four selected traditional verses: saints, sun, moon, and trumpet; this open-ended spiritual has no definitive complete verse list.](https://en.wikipedia.org/wiki/When_the_Saints_Go_Marching_In) |
| Auld Lang Syne | 5 | 85 | [Five Burns stanzas, each with chorus.](https://en.wikisource.org/wiki/Auld_Lang_Syne) |
| Oh! Susanna | 3 | 75 | [Three Foster stanzas, each with chorus; notation only.](https://en.wikipedia.org/wiki/Oh!_Susanna) |
| Scarborough Fair | 8 | 152 | [Eight stanzas of the Kidson (1891) dialogue, using the existing traditional lesson melody.](https://en.wikipedia.org/wiki/Scarborough_Fair_(ballad)) |
| Greensleeves | 18 | 306 | [All eighteen stanzas of A new Courtly Sonet (1584), with refrain after each.](https://en.wikisource.org/wiki/A_Handful_of_Pleasant_Delights/A_new_Courtly_Sonet,_of_the_Lady_Greensleeues) |
| O Christmas Tree | 3 | 51 | [Three traditional O Tannenbaum stanzas.](https://en.wikipedia.org/wiki/O_Tannenbaum) |
| The First Noel | 6 | 150 | [Six traditional stanzas, each with Noel refrain.](https://hymnary.org/text/the_first_noel_the_angel_did_say) |

`tools/practice-verses.json` records the chosen editions and original score fingerprints.
Run `node tools/prepare_practice_verses.mjs` to regenerate the expanded files offline;
`--check` verifies them without writing. The first cycle is checked against its original
fingerprint before expansion, so regeneration cannot accidentally multiply the verse count.
The independent melody audit checks every verse against the transcribed score.
Portable SKL2 files share repeated bar data; their expanded bar indexes add 5,552 bytes
across the library. The built-in bank stores each original cycle once with a verse count,
so its payload remains 19,253 bytes (plus a 36-byte verse table). Playback maps verse
positions to that cycle without a whole-song RAM allocation or new audio processing.

## Australian anthem

**Advance Australia Fair** includes both official anthem verses, with a section marker
at each verse start: 42 written bars (21 per verse), 140 note events, G major, G3–C5.
The quarter-note pickup and three-beat closing bar are retained for each verse.
This is a melody-only lesson without an instrumental introduction or accompaniment.
Existing song identifiers stay unchanged; the anthem is appended as factory ID 34 and
appears alphabetically in the picker.

The [official anthem page](https://www.pmc.gov.au/honours-and-symbols/australian-national-symbols/australian-national-anthem)
defines the two-verse form. The melody follows the
[Australian Folk Music score](https://australianfolkmusic.com.au/wp-content/uploads/2017/02/advanceaustraliafair.pdf).
That older score prints historical lyrics; this lesson contains notation only.
Regenerate with `node tools/prepare_practice_anthem.mjs`; `--check` verifies the file.

## Waltzing Matilda

The familiar **Marie Cowan version** includes all four verses, each with its chorus:
64 bars (four 16-bar verse/chorus cycles), 364 note/rest events, C major, G3–C5.
Verse starts are marked sections. The lesson preserves the dotted-eighth/sixteenth
rhythms and the written rest at the end of the verse. The instrumental introduction
is omitted. Existing factory IDs are preserved; this song is appended as ID 35.

The melody and four-verse form follow the
[Victorian Folk Music Club score](https://www.vfmc.org.au/FiresideFiddlers/WaltzingMatildaCowanC.pdf).
Regenerate offline with `node tools/prepare_practice_matilda.mjs`; `--check` verifies
that the portable lesson matches the maintained transcription.

## Added traditional melodies

- **Jingle Bells**: James Lord Pierpont's melody in C major, 4/4: the complete 16-bar verse followed by
  the complete 16-bar chorus. Written breathing rests remain in the verse and need no keypress.
  [Traditional sung melody reference](https://pghardy.net/tunebooks/pgh_xmas_tunebook.abc).
  This is the familiar modern chorus; the [1857 first edition](https://www.gutenberg.org/ebooks/10535) has a different chorus.
- **Silent Night**: Franz Xaver Gruber, transposed from D to C, in 6/8. The complete 12-bar sung verse retains
  its written breathing rests, final release and chromatic note. Rests advance automatically; instrumental
  postlude bars are omitted.
  [Public-domain original-score transcription](https://www.mutopiaproject.org/ftp/GruberFX/stille-orig/stille-orig.ly),
  transcribed by Peter Chubb for Mutopia.
- **We Wish You a Merry Christmas**: traditional melody in C, 3/4: opening refrain, the full good-tidings
  section, then the closing refrain (24 bars plus the notated pickup).
  The opening pickup is a quarter note; the last bar has two beats.
  [John Chambers' traditional tune collection](https://trillian.mit.edu/~jc/music/abc/demo/Tunes/WeWishYouAMerryChristmas.abc).
- **Deck the Halls**: traditional Welsh melody in C, 4/4, including the chromatic F-sharp.
  [John Chambers' traditional tune collection](https://trillian.mit.edu/~jc/music/abc/mirror/back.numachi.com/Deck_the_Halls.abc).
- **Joy to the World**: the public-domain ANTIOCH soprano melody attributed to Handel and Lowell Mason,
  transposed from D to C, in 2/4, with the original dotted-eighth/sixteenth rhythm.
  [Open Hymnal melody](https://openhymnal.org/Abc/Joy_To_The_World-Antioch.abc).

- **Happy Birthday**: the complete four-phrase melody in C, 3/4, with a one-beat pickup
  and the octave leap in the third phrase (25 played notes). The tune comes from Mildred Hill's
  *Good Morning to All*; see the [original publication catalogue](https://www.themorgan.org/music-manuscripts-and-printed-music/113636).

The descriptions below describe one melody cycle. Multi-verse lessons now write out the cycles
for the selected complete verse form; see the verse table above.
Silent Night, Deck the Halls and Joy to the World already include their complete verse melodies, including
both closing peace phrases, all four Deck the Halls phrases and the final repeated nature-sing phrases respectively.

## Additional complete melodies

All ten additional melodies are included in `firmware/practice/`. Existing built-in song
identifiers stay unchanged. Pickups, dotted values, rests, accidentals and cross-bar ties are retained;
only the initial attack of a tied note needs a keypress. Different lyric verses using the same melody
are written out according to the selected verse table above.

| Song | Key | Melody cycle | Bars per cycle, including pickup |
|---|---|---|---:|
| Frère Jacques | C major | All four phrases, each repeated | 8 |
| London Bridge | C major | Both four-bar phrases | 8 |
| Amazing Grace | G major | Complete familiar NEW BRITAIN melody, Excell setting, including both tied phrase endings | 17 |
| When the Saints Go Marching In | C major | All four sung phrases and written rests | 17 |
| Auld Lang Syne | G major | Verse and chorus | 17 |
| Oh! Susanna | G major | Both verse phrases and chorus | 25 |
| Scarborough Fair | E Dorian | Complete traditional verse, including held phrase endings | 19 |
| Greensleeves | E minor | Both verse phrases and both refrain phrases | 17 |
| O Christmas Tree | C major | Repeated opening, contrasting middle, closing opening | 17 |
| The First Noel | C major | Both verse phrases and the Noel refrain | 25 |

Melody references (accompaniments are not included):

- [Frère Jacques — traditional melody transcription](https://trillian.mit.edu/~jc/music/abc/mirror/back.numachi.com/Frere_Jacques.abc).
- [London Bridge — melody staff](https://portenotes.lacultureataporte.fr/piano/repertoire/london-bridge),
  with note values doubled for the beginner 4/4 presentation.
- [Amazing Grace / NEW BRITAIN — Open Hymnal score](https://openhymnal.org/Pdf/Amazing_Grace-New_Britain.pdf)
  and [ABC source](https://openhymnal.org/Abc/Amazing_Grace-New_Britain.abc), Edwin Othello Excell setting.
  The lesson preserves all 16 bars and the pickup, including the five-beat held D5 and final five-beat G4;
  tied continuations never require a second keypress.
- [When the Saints Go Marching In — traditional melody](https://trillian.mit.edu/~jc/music/abc/demo/Tunes/WhenTheSaintsGoMarchingIn.abc).
- [Auld Lang Syne — Elias Howe, The Musician's Companion, 1842](https://trillian.mit.edu/~jc/music/book/EliasHowe/MusiciansCompanionP1/10041_Auld_Lang_Syne.abc),
  melody transcribed by John Chambers; one verse and chorus per stanza, repeated for all five Burns stanzas.
- [Oh! Susanna — traditional Foster melody transcription](https://trillian.mit.edu/~jc/music/abc/mirror/back.numachi.com/Oh_Susanna_.abc).
- [Scarborough Fair — traditional melody transcription](https://trillian.mit.edu/~jc/music/abc/mirror/mindspring.com/~thornton.rose/Scarborough_Fair.abc).
- [Greensleeves — public-domain soprano transcription](https://www.mutopiaproject.org/ftp/Traditional/greensleeves/greensleeves.ly),
  typeset by Steve Dunlop for Mutopia.
- [O Christmas Tree — traditional melody reference](https://pghardy.net/tunebooks/pgh_xmas_tunebook.abc),
  transposed from D to C; opening repeats expanded and accompaniment omitted.
- [The First Noel — Open Hymnal melody](https://openhymnal.org/Abc/The_First_Noel-The_First_Noel.abc),
  transposed from D to C, including separate half-note and quarter-note syllables in the refrain.

## Complete 1929 popular songs

Two additional lessons in `firmware/practice/` retain the complete vocal
melody cycle, including the less familiar contrasting sections. The piano introductions
and accompaniment are omitted. Existing built-in identifiers remain unchanged;
these are appended and appear in the alphabetical picker.

| Song | Key | Included form | Written bars, including pickup |
|---|---|---|---:|
| Singin' in the Rain | G major | 32-bar refrain, 24-bar contrasting verse, then the full refrain again (D.S. al Fine) | 89 |
| Ain't Misbehavin' | C major | 16-bar verse and complete 32-bar AABA refrain with the final ending | 48 |

- **Singin' in the Rain**: Nacio Herb Brown, 1929. The lesson follows the vocal
  staff of the [score](https://www.sheetmusicsinger.com/wp-content/uploads/2022/07/Singing-in-the-Rain.pdf),
  preserving dotted rhythms, ties and the chromatic verse. The opening quarter-note
  pickup is balanced by omitting the final quarter rest. Piano octave doublings are
  not copied into the melody. Range: D-flat4–E5; 277 written note/rest events.
- **Ain't Misbehavin'**: Fats Waller and Harry Brooks, 1929. The lesson follows
  the [original score](https://www.sheetmusicsinger.com/wp-content/uploads/2022/05/Aint-Misbehavin-1929.pdf),
  transposed from E-flat to C. The isolated lyric track in the
  [James Pitt-Payne MIDI](https://www.sheetmusicsinger.com/wp-content/uploads/2022/05/Aint_Misbehavin_1929.mid)
  was used to crosscheck pitches and timing. Extra identical lyric/refrain repeats
  are omitted; held notes are tied, including the final seven-beat C5. Range: C4–D5;
  206 written note/rest events.

All eight requested pop songs now have compact user-library lessons generated from
the supplied files in `midi-source/`: Yesterday, Can't Help Falling in Love, Stand by
Me, Hallelujah, Perfect, Someone Like You, Let It Be and Imagine. Imagine uses the
updated MIDI's separate English Horn lead through its final note. These are
supplied-arrangement reductions installed in the factory bank alongside
the original 22 built-ins.
See [conversion choices, source audit and loading instructions](practice-midi-imports.md).

The supplied A-Team, Star Trek, Star Wars and Axel F themes are also converted into
compact factory lessons. The manually cleaned Star Wars and Axel F melodies
are used directly. All twelve files are available in the combined download;
the four new themes also have a separate pack. All twelve are built in; the ten user
song slots remain available for additional lessons.

## Melody audit and regression checks

The original 22 lessons were checked against the melody sources recorded in
`tests/practice_reference.json`. The reference contains an independent melody-only
transcription, with explicit bars, transposition, meter, pickup and source notes.
`python3 tests/practice_scores_test.py` compares every pitch, duration, rest and tie
with the factory SKL2 files and checks complete reference bars. It runs in the normal
host suite; native practice tests also play through every lesson and validate the
notation and physical keyboard range. These are score comparisons and simulated
keypresses, not a hardware listening test.

The original 20-song audit corrected Jingle Bells' repeated-note subdivisions in both corresponding
chorus bars, restored its final half-bar rest,
and separated the two same-pitch “No-el” syllables in The First Noel. Joy to the
World now uses the familiar Open Hymnal descending G–F–E figure in bar 9 instead
of the G–F–G variant in the previous Mutopia setting. Amazing Grace retains the
previously corrected Excell melody and held endings. The other 17 melodies match
their documented settings without changes.

Traditional tunes have variants. Silent Night intentionally retains Gruber's
original soprano, including the chromatic neighbor and breathing rests; it differs
from later English hymn versions. Greensleeves retains the documented Mutopia
hymn melody and its separate same-pitch syllables. Oh! Susanna's chorus repeated
E notes were also checked against the first-voice staff of the
[1848 score](https://archive.org/details/OhSusannaOriginal1848SheetMusic);
slurs between different pitches are not encoded as ties.

Additional references for the original beginner lessons:

- [Twinkle Twinkle — Everyday Song Book melody](https://trillian.mit.edu/~jc/music/book/EverydaySongBook/112_Twinkle_Twinkle_Little_Star.abc).
- [Mary Had a Little Lamb — melody and solfa](https://www.freedeliciousmusic.org/free-music/kindergarten-songs/mary-had-a-little-lamb/),
  using the four repeated E notes in the third phrase.
- [Ode to Joy — Open Hymnal melody](https://openhymnal.org/Abc/Joyful_Joyful_We_Adore_Thee-Ode_To_Joy.abc),
  transposed from G to C.
- [Happy Birthday — piano score](https://www.makingmusicfun.net/htm/f_printit_free_printable_sheet_music/happy-birthday-intermediate-piano),
  using the dotted-pickup version, without an extra held-name bar.

## Uploaded songs

The Star Wars, Axel F and Smoke on the Water excerpts have been removed. Add your complete MIDI melodies through
the editor's Practice tab. Ten user entries share compact storage; see [the library guide](practice-format.md).

## Factory bank and imported songs

The firmware includes the twelve supplied MIDI arrangements: A-Team (Theme), Axel F (Theme), Can't Help
Falling in Love, Hallelujah, Imagine, Let It Be, Perfect, Someone Like You, Stand by Me, Star Trek (Theme),
Star Wars (Theme), and Yesterday. They are installed automatically alongside the original 22 lessons and
sorted together in the picker. They do not consume the ten uploaded-song slots. Conversion choices and source
limitations are recorded in [the import audit](practice-midi-imports.md).

All built-ins use the same SKL2 notation format as uploads. `firmware/practice/catalog.json` fixes their IDs;
`tools/gen_practice_bank.py` validates titles, lengths and checksums and embeds the compact data in the
application. All 36 songs are part of `flash.bin`, so M-Flasher installs them with the firmware.
The dedicated Practice pool is 232 KiB physically (217.5 KiB of notation pages). Back up uploaded lessons before installing this layout;
the catalogs and data mapping have moved. Use M-Flasher for the initial installation because older
Undertow in-app updaters reject the enlarged application region. Later in-app updates support it.
