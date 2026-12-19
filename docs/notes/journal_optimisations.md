# Journal des optimisations séquentielles

Mesures locales de validation (MacBook Apple Silicon, 4 cœurs P + 4 cœurs E,
clang 21, `-O3 -mcpu=native`). Elles servent à orienter le développement ; les
chiffres du rapport proviennent des campagnes de mesure scriptées
(`scripts/benchmarks/`).

## Backtracking (n = 12, nœuds visités / temps)

| Version | Idée | Nœuds | Temps |
|---|---|---:|---:|
| v0 | valeurs 1..n, tableau | 58 481 651 | 1,67 s |
| v1 | valeurs n..1 | 12 010 074 | 0,42 s |
| v2 | + symétrie miroir | 6 692 036 | 0,23 s |
| v3 | + masque 64 bits | 6 692 036 | 0,033 s |
| v4 | recherche par position | 7 831 339 | 0,040 s |

- Hypothèse initiale : v4 (case libre la plus à gauche) devait réduire l'arbre.
  **Réfutée** : v4 visite 17 % de nœuds de plus que v3 et est plus lente
  (n = 15 : 26,1 s contre 16,9 s). Placer d'abord les grandes valeurs, qui ont
  le moins de positions, élague plus tôt.

## Méthode de Godfrey (n = 15)

| Variante | Temps | Commentaire |
|---|---:|---|
| `godfrey_ref` : 1 produit 128 bits par facteur, sortie anticipée si S_k = 0 | 7,38 s | référence |
| produits groupés en 64 bits (borne \|S_k\| ≤ 2n−k−1) | 6,15 s | −17 % |
| + copie miroir de x (accès contigus) | 6,0 s | gain dans le bruit, conservé (code plus régulier) |
| + produit sans branche (les zéros se propagent) | 5,02 s | −18 % : les tests S_k = 0 étaient mal prédits |
| + 4 accumulateurs indépendants | 5,5 s | **pire**, retiré |
