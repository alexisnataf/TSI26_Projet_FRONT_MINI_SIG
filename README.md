# Les Règles pour tous 
## Ubuntu : 

**sudo apt update && sudo apt install build-essential cmake libgdal-dev**

## Build and Run

**git clone https://github.com/alexisnataf/TSI26_Projet_FRONT_MINI_SIG.git <br>
cd TSI26_Projet_FRONT_MINI_SIG <br>
cmake -S . -B build <br>
cmake --build build <br>
./build/projet_geomatique** <br>

Vous devez avoir sur le terminal :

"Projet géomatique TSI26 Front OK <br>
GDAL ..."

## Indispensables 

1. Pour chaque fonctionnalité veuillez créer une branche spécifique en suivant cette ordre : <br>
   **git checkout main <br>
   git pull <br>
   git checkout -b n<USnumero_nom_de_la_branche>** <br> 
3. Ne poussez jamais vers le main avant qu'un/une devops ne le valide.
