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

**Vecteur**

- Intersecter : Entrée = 2 chemin de couches vecteurs appartenant au projet, sortie = un chemin d'enregistrement d'une couche vecteur
- Zone tampon : Entrée = 1 chemin de couche vecteur appartenant au projet, un rayon de tampon à choisir par l'utilisateur, sortie =
- Centroïdes : Entrée = 1 chemin de couche vecteur appartenant au projet avec entités de surface, sortie = 1 chemin d'enregistrement d'une couche vecteur contenant des ponctuels centroïdes des surfaces
- De morceaux multiples à morceaux uniques : Entrée = 1 chemin de couche vecteur appartenant au projet avec plusieurs entités, sortie = 1 chemin d'enregistrement d'une couche vecteur créé contenant une unique entité regroupant toutes ces entités
- Exctraction emprise : Entrée = 1 chemin de couche vecteur appartenant au projet, sortie = 1 chemin d'enregistrement d'une couche vecteur emprise
- Sélection par attributs : Entrée = 1 chemin de couche vecteur appartenant au projet, sortie = la même couche mais les attributs sélectionnés sont mis en valeur
- Sélection par localisation : Entrée = 1 chemin de couche vecteur appartenant au projet + le chemin d'une couche emprise appartenant au projet, sortie = la même couche mais les attributs sélectionnés sont mis en valeur
- Sélection dans un rayon : Entrée = 1 chemin de couche vecteur appartenant au projet + 1 rayon à entrer par l'utilisateur, sortie = la même couche mais les attributs sélectionnés sont mis en valeur
- Rasteurisation : Entrée = 1 chemin de couche vecteur appartenant au projet, sortie = 1 chemin d'enregistrement de la couche raster créée

**Raster**

- Calculatrice : Entrée = 1 chemin de couche raster appartenant au projet + 1 champ où l'utilisateur entre le calcul souhaité, sortie = 1 chemin d'enregistrement de la couche raster créée
- Hillshade : Entrée = 1 chemin de couche raster appartenant au projet, sortie = 1 chemin d'enregistrement de la couche raster créée
- Pente : Entrée = 1 chemin de couche raster appartenant au projet, sortie = 1 chemin d'enregistrement de la couche raster créée
- Aspect : Entrée = 1 chemin de couche raster appartenant au projet, sortie = 1 chemin d'enregistrement de la couche raster créée
- Extraction de l'emprise : Entrée = 1 chemin de couche raster appartenant au projet, sortie = 1 chemin d'enregistrement de la couche vecteur créée
- Extraction selon une emprise : Entrée = 1 chemin de couche raster appartenant au projet + 1 chemin de couche emprise appartenant au projet, sortie = 1 chemin d'enregistrement de la couche raster créée
- Lignes de niveau : Entrée = 1 chemin de couche raster appartenant au projet + 1 champ où l'utilisateur entre la distance entre les lignes souhaitée, sortie = 1 chemin d'enregistrement de la couche vecteur créée
- Rugosité : Entrée = 1 chemin de couche raster appartenant au projet, sortie = 1 chemin d'enregistrement de la couche raster créée
- Vectorisation : Entrée = 1 chemin de couche raster appartenant au projet, sortie = 1 chemin d'enregistrement de la couche vecteur créée

**Traitement 3D**

### Deuxième barre supérieure (les icons) :

* Enregistrer projet (clique unique) *Crtl+S*
* Importer couche (clique ouvrant l'explorateur)
* Sélection (clique unique) : L'utilisateur passe en mode sélection et peux cliquer sur des entités de la couche sélectionnée. Les entités seront mis en évidence.
* Inverser sélection (clique unique) : Inverse les entités sélectionnées de la couche en cours avec les non-sélectionnées.
* Intéroger entité (clique unique) : L'utilisateur peut cliquer sur une entité afin d'obtenir ses informations. Suite au clique, les informations apparaissent dans un modale où rien ne peut être modifié.
* Toolbox (clique ouvrant un modale) : Un modale s'ouvre avec une barre de recherche et deux menus déroulants (vecteur, raster) reprenant les outils cités plus haut.
* Table d'attributs (clique ouvrant un nouveau pannel) : Ouvre un pannel venant du bas de la page avec la table d'attributs de la couche en cours.
* Table d'attributs des entités sélectionnées (clique ouvrant un nouveau pannel) : Ouvre un pannel venant du bas de la page avec la table d'attributs des entités sélectionnées de la couche en cours.
* Retour en arrière (clique unique) : Annule le dernier changement effectué par l'utilisateur.
* Retour en avant (clique unique) : S'il est disponible, refait le dernier changement annulé par l'utilisateur.
* Refresh (clique unique) *F5* : Actualise la page.

### Unique barre inférieure :

* Changement de SRC (clique ouvrant un modale) : Un modale s'ouvre et propose une liste de SCR possible. Lorsque l'utilisateur clique sur le bouton, la vue s'adapte au nouveau SCR sélectionné.
* Rotation (champs de texte) : L'utilisateur peut introduire une valeur pour modifier la rotation de la carte.
* Inclinaison (champs de texte) :
  * Si mode 3D : L'utilisateur peut introduire une valeur pour modifier l'inclinaison de la vue 3D de la carte.
  * Sinon, champs de texte grisé et non modifiable.
* Zoom/Echelle (champs de texte) : L'utilisateur peut introduire une valeur pour modifier le niveau de zoom de la carte.
* Coordonnées (champs de texte) : L'utilisateur peut introduire une valeur pour choisir la position du centre de la carte.

### Clique droit sur une couche dans le panneau "Couches" :

* Zoom sur la couche (clique unique) : Zoom la vue sur l'emprise totale de la couche en fonction de son centroïde.
* Renommer la couche (clique unique) : L'utilisateur peut renommer la couche (uniquement dans le projet en cours).
* Dupliquer la couche (clique unique) : Créé une copie de la couche.
* Supprimer la couche (clique unique) *suppr* : Supprime la couche du projet en cours.
* Table d'attributs (clique ouvrant un nouveau pannel) : Ouvre un pannel venant du bas de la page avec la table d'attributs de la couche en cours.
* Exporter (clique ouvrant l'explorateur) : Ouvre l'explorateur de fichiers pour choisir le dossier voulu afin d'enregistrer la couche.
* SCR de la couche (clique ouvrant un modale) : Un modale s'ouvre et propose une liste de SCR possible. Lorsque l'utilisateur clique sur le bouton, le SCR de la couche s'adapte au nouveau SCR sélectionné.
* Style (clique ouvrant un modale) : Ouvre le gestionnaire de style permettant de choisir le style de la couche sélectionnée. Interface **à discuter**.
* Ouvrir le chemin (clique ouvrant un nouveau pannel) : Ouvre l'explorateur au niveau du fichier correspondant à la couche.
