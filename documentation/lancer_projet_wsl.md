# Lancer le projet sous Windows avec WSL et Docker

L'application est une fenêtre Linux qui tourne dans un conteneur Docker. Sous Windows, il faut lancer Docker Compose **depuis un terminal Ubuntu (WSL)** pour que cette fenêtre puisse s'afficher.

## Installation (une seule fois)

**Prérequis :** Windows 11 et [Docker Desktop](https://www.docker.com/products/docker-desktop/).

### 1. Installer Ubuntu

Dans PowerShell :

```powershell
wsl --install -d Ubuntu-24.04
```

Choisissez un nom d'utilisateur et un mot de passe (rien ne s'affiche pendant la saisie du mot de passe, c'est normal), puis tapez `exit` pour revenir à PowerShell.

Définissez ensuite Ubuntu comme distribution par défaut :

```powershell
wsl --set-default Ubuntu-24.04
```

### 2. Relier Docker à Ubuntu

Dans Docker Desktop : **Settings → Resources → WSL integration**, activez **Ubuntu-24.04**, puis cliquez sur **Apply & restart**.

### 3. Préparer l'affichage

Ouvrez un terminal Ubuntu :

- **dans VS Code** : flèche **˅** à côté du **+** du terminal, puis **Ubuntu-24.04 (WSL)** (redémarrez VS Code s'il n'apparaît pas) ;
- **ou dans PowerShell** : tapez `wsl`.

Puis créez le fichier attendu par le `docker-compose.yml` :

```bash
touch ~/.Xauthority
```

## Lancer l'application

1. Démarrez Docker Desktop.
2. Dans un terminal Ubuntu, placez-vous à la racine du projet. Le disque `C:\` se trouve dans `/mnt/c` :

   ```bash
   cd /mnt/c/chemin/vers/TSI26_Projet_FRONT_MINI_SIG
   ```
3. Lancez le projet :

   ```bash
   docker compose up --build
   ```

Le premier build prend plusieurs minutes, les suivants sont plus rapides. La fenêtre s'ouvre ensuite sur le bureau Windows, et le terminal affiche :

```
Projet Géomatique TSI26 Front OK
GDAL ...
```

Pour importer les bâtiments 3D dans la base (une seule fois), suivez la section « Base de données 3D » du [README](../README.md).

## Arrêter le projet

Fermez la fenêtre de l'application, faites `Ctrl+C` dans le terminal, puis :

```bash
docker compose down
```

⚠️ N'ajoutez **jamais** `-v` : cette option supprime les données de la base.

## En cas de problème

| Problème                                                    | Solution                                                                                                                                                                                 |
| ------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `docker` est introuvable dans Ubuntu                       | Vérifiez que Docker Desktop est démarré et que l'étape 2 est faite.                                                                                                                  |
| `could not connect to display`                             | Vérifiez que vous êtes dans le terminal Ubuntu et que `echo $DISPLAY` affiche `:0`. Sinon, lancez `wsl --shutdown` dans PowerShell, redémarrez Docker Desktop, puis réessayez. |
| `~/.Xauthority` est un dossier                             | Docker l'a créé à la place du fichier. Lancez `docker compose down`, puis `sudo rmdir ~/.Xauthority && touch ~/.Xauthority`.                                                      |
| `Failed to create OpenGL context`                          | Ajoutez `LIBGL_ALWAYS_SOFTWARE: 1` dans `environment` du service `front` du `docker-compose.yml`.                                                                                |
| Le message `The "HOST_NAME" variable is not set` s'affiche | Sans conséquence, vous pouvez l'ignorer.                                                                                                                                                |

Pour voir les messages de l'application :

```bash
docker compose logs front
```
