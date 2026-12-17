# RéGIS — Installer et lancer l'application

RéGIS s'installe sur **Ubuntu 24.04** ou **Ubuntu 26.04** (un PC Ubuntu, ou Ubuntu dans WSL sous Windows).
Aucune compilation n'est nécessaire : l'installateur télécharge tout seul ce dont l'application a besoin (Qt, GDAL, PROJ).

### 1. Connaître sa version d'Ubuntu

```bash
lsb_release -d
```

### 2. Télécharger l'installateur

Sur la page [Releases](https://github.com/alexisnataf/TSI26_Projet_FRONT_MINI_SIG/releases) du dépôt, téléchargez le fichier qui correspond à votre version :

| Votre Ubuntu | Fichier à télécharger |
|---|---|
| 24.04 | `regis_<version>_ubuntu24.04_amd64.deb` |
| 26.04 | `regis_<version>_ubuntu26.04_amd64.deb` |

### 3. Installer

Dans un terminal, depuis le dossier où se trouve le fichier (par exemple `~/Téléchargements`) :

```bash
sudo apt install ./regis_1.0.0_ubuntu24.04_amd64.deb
```

Le `./` est indispensable : il indique à `apt` qu'il s'agit d'un fichier local.

### 4. Lancer RéGIS

- Ouvrez **RéGIS** depuis le menu des applications, ou
- tapez `projet_geomatique` dans un terminal.

### Sous Windows (avec WSL)

1. Dans PowerShell : `wsl --install -d Ubuntu-24.04`, puis redémarrez le PC.
2. Ouvrez « Ubuntu » et copiez l'installateur depuis vos Téléchargements Windows :
   ```bash
   cp /mnt/c/Users/<votre_nom>/Downloads/regis_1.0.0_ubuntu24.04_amd64.deb ~
   sudo apt install ~/regis_1.0.0_ubuntu24.04_amd64.deb
   ```
3. RéGIS apparaît dans le menu Démarrer de Windows (dossier « Ubuntu »).

### Mettre à jour ou désinstaller

- **Mettre à jour** : téléchargez le nouvel installateur et relancez `sudo apt install ./regis_....deb`.
- **Désinstaller** : `sudo apt remove regis`

> Les données d'exemple (`data/`) et la base de données 3D (Docker) ne sont pas incluses dans l'installateur : voir la section « Base de données 3D » plus bas.

---

# Fabriquer l'installateur (développeurs)

Seul Docker est nécessaire. Depuis la racine du dépôt :

```bash
docker build --target deb --output dist .                                    # Ubuntu 24.04
docker build --target deb --output dist --build-arg UBUNTU_VERSION=26.04 .   # Ubuntu 26.04
```

Les installateurs sont créés dans `dist/` (ce dossier n'est pas versionné). Pour les distribuer :
1. Augmentez la version dans `CMakeLists.txt` : `project(ProjetGeomatique VERSION x.y.z ...)`.
2. Fabriquez les deux installateurs avec les commandes ci-dessus.
3. Sur GitHub : **Releases → Draft a new release**, créez un tag `vx.y.z` et joignez les fichiers `.deb` de `dist/`.

`docker build .` (sans `--target`) construit toujours l'image qui lance l'application (CI, `docker compose`).

---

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

## Documentation développeur (automatique avec Doxygen)

La documentation développeur est générée à partir du code source avec Doxygen.

**Prérequis** : Doxygen et Graphviz
- Ubuntu : `sudo apt install doxygen graphviz`
- macOS : `brew install doxygen graphviz`
- Windows : lancer Doxygen dans WSL (le Doxyfile utilise `sed` pour lire les commentaires `//`)

1. Dans le terminal, depuis la racine du dépôt, lancez `doxygen Doxyfile`
2. Enfin, ouvrez la documentation dans le navigateur :
   - macOS : dans le terminal `open doxygen/html/index.html`
   - Ubuntu : dans le terminal `xdg-open doxygen/html/index.html`
   - Windows (WSL) : dans le terminal WSL `explorer.exe .`, puis double-cliquez sur `doxygen/html/index.html`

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