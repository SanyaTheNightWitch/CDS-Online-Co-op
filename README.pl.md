# CDS Online Co-op

[![Discord: dołącz do serwera](https://img.shields.io/badge/Discord-do%C5%82%C4%85cz%20do%20serwera-5865F2?logo=discord&logoColor=white)](https://discord.gg/nyTPv7aUPQ) jeśli masz pytania lub chcesz zgłosić błąd, a nie chcesz pisać na GitHubie (po angielsku).

**Zagraj w kampanię *Conflict: Desert Storm* (2002) przez internet ze znajomym, każdy na swoim komputerze lub Steam Decku.**

Ta strona to krótka wersja po polsku. Przetłumaczyła ją sztuczna inteligencja i nie sprawdził jej jeszcze nikt, dla kogo polski jest językiem ojczystym: poprawki są mile widziane. Pełna wersja jest po angielsku: [README.md](README.md) i [INSTRUCTIONS.md](INSTRUCTIONS.md).

To nieukończony, nieoficjalny mod fanowski. Spodziewaj się błędów.

## Czego potrzebujesz
- Własnej kopii Conflict: Desert Storm, **w wersji Steam lub GOG**. Mod nie zawiera żadnych plików gry.
- Do kooperacji: dwóch osób, które mają grę i tę samą wersję moda.

Mod sprawdzono tylko w Windows 11 i na Steam Decku. W kooperacji online dwóch graczy ukończyło dotąd 5 z 15 misji (1, 2, 3, 4 i 5A); nikt nie przeszedł z nim jeszcze całej kampanii. Stan każdej misji jest na GitHubie, w [planie prac](ROADMAP.md) (po angielsku). Wersja GOG działa u jednego gracza, sami jej nie mamy. **Innych wersji gry nie sprawdzano.** Jeśli instalator nie rozpozna gry, powie o tym i niczego nie zmieni. Polska wersja gry nie jest potrzebna: polskie teksty są już w plikach wersji Steam.

## Instalacja
Wybór języka jest dostępny od wersji 0.26 beta, wersji wstępnej („Pre-release”) na stronie [Releases](../../releases). Wersja 0.24, oznaczona „Latest”, jeszcze go nie ma.

**Windows**
1. Pobierz plik ZIP i rozpakuj go.
2. Zamknij grę, uruchom `DesertStormModSetup.exe` i naciśnij **Install**. Wersja Steam zostanie znaleziona sama; dla GOG wskaż folder gry przyciskiem **Browse**. Windows może ostrzec, że program nie jest podpisany: **Więcej informacji > Uruchom mimo to**.
3. Uruchom grę jak zwykle.

**Steam Deck**
1. Przytrzymaj przycisk zasilania, przejdź do pulpitu, pobierz ten sam plik ZIP i rozpakuj go.
2. Kliknij dwa razy **Install on Steam Deck** w rozpakowanym folderze.
3. Uruchom grę jak zwykle, w trybie gry albo w trybie pulpitu.

## Wybór języka
Przed grą otwiera się małe okno. Naciśnij **Settings** i na dole po prawej, przy **Game language**, wybierz „Polski (tylko teksty)”. Gra i strony moda są wtedy po polsku. Głosy pozostają angielskie, bo gra nie ma polskich nagrań. Czcionka gry nie ma polskich liter, dlatego w grze widać na przykład „l” zamiast „ł”. Część tekstów, których gra nigdy nie przetłumaczyła, dodaliśmy sami. W kooperacji każdy może grać w swoim języku.

## Gra we dwoje
**Przez zaproszenie Steam**
1. Jedna osoba wybiera **GRA WIELOOSOBOWA > KOOPERACJA ONLINE > ZAŁÓŻ GRĘ**, potem misję, znajomego w wierszu **ZAPROŚ** i naciska Enter.
2. Druga przyjmuje zaproszenie w czacie Steam, najlepiej będąc w menu głównym gry.
3. Gospodarz wybiera **ROZPOCZNIJ GRĘ**.

**W sieci domowej (LAN) lub przez adres IP**
1. Jedna osoba zakłada grę jak wyżej. Na jej ekranie widać adres.
2. Druga wybiera **DOŁĄCZ DO GRY**, wpisuje ten adres (lub Ctrl+V) i wybiera **POŁĄCZ**.
3. Jeśli Windows zapyta o zaporę, zezwól na sieci prywatne. Przez internet najłatwiej użyć programu VPN, takiego jak Radmin VPN, Tailscale lub ZeroTier; bez VPN gospodarz musi przekierować w routerze port UDP 41700 na swój komputer.

Podawaj swój adres tylko osobom, którym ufasz.

## Gra w pojedynkę
**GRA JEDNOOSOBOWA > WŁASNE KAMPANIE > KAMPANIA Z POJAZDAMI** zawiera wszystkie 15 misji z pojazdami, czołgami celowanymi myszą i piaskownicą.

| Klawisz | Działanie |
|---|---|
| F5 | Trainer: pojazdy, ułatwienia, czołg, misje |
| F6 | Wolna kamera; wtedy F5 otwiera piaskownicę |
| F7 | Zmiana wyposażenia drużyny |
| M | Zoom minimapy |
| X (przytrzymaj) | Wstrzymanie oddechu przy lunecie |
| F11 | Liczba klatek, a w kooperacji także ping |

Na kontrolerze: przytrzymaj View (Share) i naciśnij krzyżak w górę, aby otworzyć trainer.

## Warto wiedzieć
- W kooperacji online **nie można zapisywać gry**. Gospodarz może jednak wybrać dowolną misję.
- Online gra dwóch graczy, nie więcej. Kto straci połączenie, nie wróci do trwającej misji.
- Przed dłuższą przerwą naciśnij Esc (Start): w pauzie gra czeka na drugiego gracza tak długo, jak trzeba, nawet gdy jego Steam Deck jest uśpiony. Bez pauzy kooperacja kończy się po 10 sekundach bez połączenia.
- Podzielonego ekranu i trybu versus nie sprawdzano z tym modem.

## Zgłaszanie problemów
[Otwórz „issue”](../../issues), może być po polsku: jaka misja, co się stało, oraz plik `DesertStormFix.log` z folderu gry (w kooperacji z obu komputerów). Przejrzyj go przed publikacją, może zawierać nazwy ze Steam i adresy sieciowe. Jeśli instalacja się nie uda, instalator powie dlaczego i zapisze obok siebie `CDS-setup-log.txt`: wyślij ten plik.

## Ostrzeżenia antywirusa
Niektóre antywirusy oznaczają instalator. Uważamy, że to fałszywe alarmy: program jest nowy, niepodpisany i zmienia kilka bajtów gry. Szczegóły są w [wersji angielskiej](README.md#antivirus-warnings). Nie wyłączaj z tego powodu antywirusa. Jeśli masz wątpliwości, po prostu nie instaluj moda.

## Usuwanie
Uruchom instalator ponownie i naciśnij **Remove the mod**, a na Steam Decku **Remove from Steam Deck**. Gra wróci do poprzedniego stanu, a zapisy gry zostaną.

## Autorzy
Mod powstał na bazie DesertStormFix i PivotalModKit autorstwa eSKylezZ. Wszyscy autorzy i licencje: [CREDITS.md](CREDITS.md). Conflict: Desert Storm należy do swoich właścicieli; ten projekt nie jest związany z nimi ani z Valve.

**Zrobione z użyciem AI:** własny kod tego moda, testy i teksty napisała sztuczna inteligencja (Claude firmy Anthropic), a kierował nią i testował grę człowiek.
