# **Liste des interactions de l'interface du SIG**

### Première barre supérieure :

**Projet**

* Nouveau (clique unique) *Crtl+N* :

  * Si il y a un projet en cours > modale proposant d'enregistrer le projet.
  * Sinon ouvrir une page vierge.
* Ouvrir (clique ouvrant l'explorateur) *Crtl+O* :

  * Si il y a un projet en cours > modale proposant d'enregistrer le projet.
  * Sinon ouvre l'explorateur de fichiers acceptant uniquement les formats acceptés.
* Ouvrir un projet récent (menu déroulant latéral) :

  * Propose les derniers projets ouverts dans un menu déroulant :
    * Si il y a un projet en cours > modale proposant d'enregistrer le projet.
    * Sinon ouvre le fichier choisi.
* Enregistrer (clique unique) *Crtl+S* : enregistre le projet en cours.
* Enregistrer sous… (clique ouvrant l'explorateur) *Crtl+Maj+S* : Ouvre l'explorateur de fichiers pour choisir le dossier voulu afin d'enregistrer le projet.
* Fermer (clique unique) :

  * Si le projet n'est pas enregistré > modale proposant d'enregistrer le projet puis renvoie à la page d'accueil du SIG.
  * Sinon ferme le projet et renvoie à la page d'accueil du SIG.

**Vue**

* Zoom + (clique unique) *Crtl+Maj++* : Incrémente de -1 le niveau de zoom (en fonction du tuilage).
* Zoom - (clique unique) *Crtl+Maj+-* : Incrément de +1 le niveau de zoom (en fonction du tuilage).
* Zoomer sur la couche (clique unique) : Repositionne la vue du SIG sur la couche en cours de sélection.
* Passer en vue 3D (clique unique) : La vue du SIG passe en 3D avec une inclinaison choisi arbitrairement mais fixe (à définir).

**Couche**

* Importer une couche (menu déroulant latéral) :
  * Vecteur (clique ouvrant l'explorateur) : Ouvre l'explorateur de fichiers acceptant uniquement les formats acceptés (Shapefile, Geopackage).
  * Raster (clique ouvrant l'explorateur) : Ouvre l'explorateur de fichiers acceptant uniquement les formats acceptés (GeoTiff).
  * Flux (clique ouvrant un modale) : Modale avec les champs obligatoires suivants : le type de flux (WMS, WMTS, WFS), un nom pour la couche (à remplir par l'utilisateur), l'URL du flux (à remplir par l'utilisateur).
* Exporter une couche (clique ouvrant l'explorateur) : Ouvre l'explorateur de fichiers pour choisir le dossier voulu afin d'enregistrer la couche.
* Dupliquer une couche (clique unique) : Duplique la couche sélectionnée avec un style par défaut. Le nom devra par défaut être <*Nom-de_la_couche*_duplicate>.
* Gestion de style (clique ouvrant un modale) : Ouvre le gestionnaire de style permettant de choisir le style de la couche sélectionnée. Interface **à discuter**.
* Copier le style (clique unique) : Enregistre dans le presse-papier le style de la couche sélectionnée.
* Coller le style (clique unique) :
  * Si style dans le presse-papier: applique à la couche sélectionnée le style enregistré dans le presse-papier.
  * Sinon ne fait rien.
* Ouvrir la table d'attributs (clique ouvrant un nouveau pannel) : Ouvre un pannel venant du bas de la page avec la table d'attributs de la couche en cours.

**Outils 2D**

* Vecteur:
  - Intersecter : Entrée = 2 chemin de couches vecteurs appartenant au projet, sortie = un chemin d'enregistrement d'une couche vecteur 
  - Zone tampon : Entrée = 1 chemin de couche vecteur appartenant au projet, un rayon de tampon à choisir par l'utilisateur, sortie = 
  - Centroïdes
  - De morceaux multiples à morceaux uniques
  - Exctraction emprise
  - Sélection par attribute
  - Sélection par localisation
  - Sélection dans un rayon
  - Rasteurisation

* Raster:
  - Calculatrice
  - Hillshade
  - Pente
  - Aspect
  - Extraction de l'emprise
  - Extraction selon une emprise
  - Lignes de niveau
  - Rugosité
  - Vectorisation