#!/bin/sh

# Konfiguracja
PROG=./vdisk
DISK=disk.bin

echo "=== START DEMONSTRACJI SYSTEMU PLIKOW ==="

# 1. KOMPILACJA
echo ""
echo "[1] Kompilacja programu..."
rm -f vdisk
cc virtual_disk.c -o vdisk
if [ ! -f vdisk ]; then
    echo "BLAD: Kompilacja nie powiodla sie!"
    exit 1
fi
echo "Kompilacja OK."

# 2. PRZYGOTOWANIE SRODOWISKA
echo ""
echo "[2] Czyszczenie i generowanie plikow testowych..."
rm -f $DISK plik_maly.txt .sekret "plik ze spacja.txt" plik_duzy.bin odzyskany.txt a.txt b.txt c.txt d.txt e.txt f.txt

# Male pliki
echo "To jest maly plik." > plik_maly.txt
echo "To jest plik ukryty." > .sekret
echo "Plik ze spacja." > "plik ze spacja.txt"

# GENEROWANIE PLIKU DUZEGO (> 2KB, czyli 3 bloki)
# Tworzymy linie 64 znakowa
L="................................................................"
echo $L$L$L$L > tmp_1.txt        # 256 bajtow
cat tmp_1.txt tmp_1.txt > tmp_2.txt  # 512 bajtow
cat tmp_2.txt tmp_2.txt > tmp_3.txt  # 1024 bajty (1 blok)
cat tmp_3.txt tmp_3.txt tmp_3.txt > plik_duzy.bin # ~3072 bajty (3 bloki)
rm -f tmp_1.txt tmp_2.txt tmp_3.txt

ls -l plik_maly.txt plik_duzy.bin

# 3. TWORZENIE DYSKU
echo ""
echo "[3] Tworzenie wirtualnego dysku (1MB)..."
$PROG create $DISK 1

# 4. IMPORTOWANIE PODSTAWOWE
echo ""
echo "[4] Importowanie plikow..."
$PROG import $DISK plik_maly.txt plik_maly.txt
$PROG import $DISK .sekret .sekret
$PROG import $DISK "plik ze spacja.txt" "plik ze spacja.txt"

# 5. LISTOWANIE
echo ""
echo "[5] Testowanie LS i LS -A..."
$PROG ls $DISK
echo "--- ls -a ---"
$PROG ls $DISK -a

# 6. EXPORT I INTEGRALNOSC
echo ""
echo "[6] Test integralnosci (Export)..."
$PROG export $DISK "plik ze spacja.txt" odzyskany.txt
if diff "plik ze spacja.txt" odzyskany.txt >/dev/null ; then
    echo "SUKCES: Plik odzyskany jest identyczny!"
else
    echo "BLAD: Pliki sie roznia!"
fi

# ---------------------------------------------------------
# 7. TEST FRAGMENTACJI
# ---------------------------------------------------------
echo ""
echo "[7] TEST FRAGMENTACJI (Nieciagla alokacja)"

# Resetujemy dysk dla czystego obrazu
rm -f $DISK
$PROG create $DISK 1

echo "Krok 1: Zapelnianie poczatku dysku (pliki a, b, c, d, e - po 1 bloku)..."
$PROG import $DISK plik_maly.txt a.txt
$PROG import $DISK plik_maly.txt b.txt
$PROG import $DISK plik_maly.txt c.txt
$PROG import $DISK plik_maly.txt d.txt
$PROG import $DISK plik_maly.txt e.txt

echo "MAPA (Stan poczatkowy):"
$PROG info $DISK

echo ""
echo "Krok 2: Usuwanie plikow b.txt (blok 1) i d.txt (blok 3)..."
$PROG rm $DISK b.txt
$PROG rm $DISK d.txt

echo "MAPA (Stan z dziurami):"
$PROG info $DISK

echo ""
echo "Krok 3: Import pliku f.txt (4 bloki)."
$PROG import $DISK plik_duzy.bin f.txt

echo "MAPA PO IMPORCIE (Dziury powinny zniknac):"
$PROG info $DISK

echo ""
echo "Krok 4: Weryfikacja adresow (f.txt powinien zaczynac sie od bloku 1):"
$PROG ls $DISK

# 8. KONIEC
echo ""
echo "[8] Usuniecie dysku..."
$PROG delete $DISK

echo "=== KONIEC DEMONSTRACJI ==="
