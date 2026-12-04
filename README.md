# Les Règles pour tous 
## Ubuntu : 

```
sudo apt update && sudo apt install build-essential cmake libgdal-dev
sudo apt install qt6-base-dev  
```

## Build and Run

```
git clone https://github.com/alexisnataf/TSI26_Projet_FRONT_MINI_SIG.git
cd TSI26_Projet_FRONT_MINI_SIG
cmake -S . -B build
cmake --build build
./build/projet_geomatique 
```

Vous devez avoir sur le terminal :

```
"Projet géomatique TSI26 Front OK
GDAL ..."
```

## Indispensables 

1. Pour chaque fonctionnalité veuillez créer une branche spécifique en suivant cette ordre :
```
   git checkout main
   git pull
   git checkout -b <USnumero_nom_de_la_branche>
```
2. Il est fortement REcommandé de mettre à jour Qt pour avoir Qt6 :
   **sudo apt install qt6-base-dev**
4. Ne poussez jamais vers le main avant qu'un/une devops ne le valide.

## Utiliser la bibliothèque du Back

1. Récupérez la dernière version du Back :
```
git pull --no-rebase --no-edit origin main
rm -rf build && cmake -S . -B build && cmake --build build
```
2. Les fonctions disponibles dans le DOSSIER **include/geoback/** du dépôt back : https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG
3. Pour les inclure dans votre code et les appeler :
```cpp
#include "geoback/version.hpp"
std::cout << geoback::gdalVersion() << std::endl;
```
4. **NE JAMAIS MODIFIER LES FICHIERS DU BACK SANS DEMANDER AUX BACKEURS ET SCRUM MASTERS**

## Base de données 3D (bâtiments Lyon 1er arrondissement CityGML)

**Prérequis :** Docker installé (vérifier avec `docker compose --version`).
- Sur Ubuntu : si une commande affiche `permission denied`, la relancer avec `sudo` devant.

1. Le fichier **bati-lyon-2154.gml** est fourni dans le dossier **data/citygml**
2. Voici la marche à suivre pour lancer la base avec docker-compose et importer les données (une seule fois) à partir de la racine du projet :
```bash
docker compose up -d db
docker compose --profile import run --rm import
```
3. Pour vérifier que l'import a réussi : 
```bash
docker compose exec db psql -U postgres -c "SELECT count(*) FROM citydb.feature;"
```
- Doit afficher : **46030**

4. Commandes supplémentaires Docker : 
- **Démarrer** la base : 
```bash
docker compose up -d db
```
- **Arrêter** la base :
```bash
docker compose down
```

5. ⚠️ **NE JAMAIS FAIRE :** 
```bash
docker compose down -v
```
- Cette commande **SUPPRIME** toutes les données sauvegardées.

## Diagramme UML
[![](https://img.plantuml.biz/plantuml/svg/RL3B2i8m4BplL-IeXrpq9Y85Yo9uyE2zX7HR0saMDbjHyEDD7vHItLEOcTsPIHR5iBIDXqiGvCfOLFkFrcgRBv5D3d2arZwmUA8LOeVU9ovHPwG69G40qtDOkf4BiWIlhWxug_JlcX8-cWpeQCWcfYp_c5cKpZoAen2COon6iTO7DJK1kBC9iI9kJAVisK48yxxf_icthobB9_jp703wWcgdQfJ24d6vMaC_6OOo_UiN)](https://editor.plantuml.com/uml/RL3B2i8m4BplL-IeXrpq9Y85Yo9uyE2zX7HR0saMDbjHyEDD7vHItLEOcTsPIHR5iBIDXqiGvCfOLFkFrcgRBv5D3d2arZwmUA8LOeVU9ovHPwG69G40qtDOkf4BiWIlhWxug_JlcX8-cWpeQCWcfYp_c5cKpZoAen2COon6iTO7DJK1kBC9iI9kJAVisK48yxxf_icthobB9_jp703wWcgdQfJ24d6vMaC_6OOo_UiN)

## Rôles de l'équipe

#### Product Owner
- Diego
#### Scrums masters
**Front**: 
- Alexis

**Back**:
- Nolvides

#### Testeurs:
**MOA & MOE**:
- Garance
- Tom

#### DevOps
- Yasmine
- Romain

#### Dev
##### Front
- Oumaima
- Safira
- Emma
- Daouda
- Florian
#### Back
- Ashraf
- Souhaib
- Adnan
- Malek
- Nino


## Première maquette

![carte](documentation/carte_maquette.jpg "maquet du menu")