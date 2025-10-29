# 🚀 HyperVIntrospector


**Développé par**: Ayi NEDJIMI Consultants
**Version**: 1.0

# 🚀 Vérifier installation Hyper-V


# 🚀 Vérifier appartenance au groupe


# 🚀 Ajouter l'utilisateur actuel (nécessite admin)


## 📋 Description

HyperVIntrospector est un outil d'analyse et d'audit des machines virtuelles Hyper-V. Il énumère toutes les VMs configurées sur l'hôte, vérifie leurs paramètres de sécurité (Secure Boot, vTPM), analyse les chaînes de snapshots, identifie les disques virtuels et leur état de chiffrement.

### Fonctionnalités principales

- **Énumération complète des VMs** : Liste toutes les VMs Hyper-V via WMI
- **État des VMs** : En cours, Arrêtée, Sauvegardée, Pause, etc.
- **Sécurité des VMs** :
  - Secure Boot (activé/désactivé)
  - vTPM (Virtual Trusted Platform Module)
- **Gestion des snapshots** :
  - Comptage des points de contrôle
  - Détection des chaînes longues (> 5 snapshots)
- **Disques virtuels** :
  - Chemins VHD/VHDX
  - Vérification de chiffrement (via VirtDisk API)
- **Alertes automatiques** :
  - Secure Boot désactivé
  - Absence de vTPM
  - Trop de snapshots
  - Disques non chiffrés
- **Export CSV UTF-8** : Rapport complet pour audit
- **Logging détaillé** : Traçabilité dans %TEMP%


# 🚀 Activer Hyper-V

# 🚀 Redémarrer

# 🚀 Créer une VM Gen2

# 🚀 Activer Secure Boot

# 🚀 Ajouter vTPM

# 🚀 Vérifier

# 🚀 Créer plusieurs snapshots

# 🚀 Vérifier

## 📌 Prérequis

- **OS** : Windows 10/11 Pro/Enterprise ou Windows Server 2016+
- **Rôle Hyper-V** : Hyper-V installé et actif
- **Privilèges** :
  - Administrateur
  - Membre du groupe "Hyper-V Administrators"
- **Compilateur** : Visual Studio 2019/2022 avec SDK Windows 10+


## Compilation

1. Ouvrez **Developer Command Prompt for VS**
2. Naviguez vers le répertoire du projet
3. Exécutez :

```batch
go.bat
```

Le script compile avec :
- `/EHsc` : Gestion exceptions C++
- `/W4` : Warnings niveau 4
- `/std:c++17` : Standard C++17
- `/D _WIN32_DCOM` : Support COM/WMI
- Libs : `wbemuuid.lib`, `virtdisk.lib`, `ole32.lib`, `oleaut32.lib`, `comctl32.lib`


## 🚀 Utilisation

### Lancement

```batch
HyperVIntrospector.exe
```

**Important** : Exécutez en tant qu'administrateur ET assurez-vous d'être membre du groupe "Hyper-V Administrators".

### Vérification des prérequis

```powershell
Get-WindowsOptionalFeature -Online -FeatureName Microsoft-Hyper-V

Get-LocalGroupMember -Group "Hyper-V Administrators"

Add-LocalGroupMember -Group "Hyper-V Administrators" -Member $env:USERNAME
```

### Interface

L'interface affiche une ListView avec les colonnes suivantes :

| Colonne | Description |
|---------|-------------|
| **Nom VM** | Nom de la machine virtuelle |
| **État** | État actuel (En cours, Arrêtée, Sauvegardée, etc.) |
| **Secure Boot** | Oui/Non - Activation de Secure Boot UEFI |
| **vTPM** | Oui/Non - Présence d'un TPM virtuel |
| **Snapshots** | Nombre de points de contrôle |
| **Chemin VHD** | Chemin du disque dur virtuel principal |
| **Chiffrement** | État de chiffrement du VHD |
| **Notes** | Alertes et recommandations |

### Boutons de contrôle

- **Lister VMs** : Énumère toutes les VMs Hyper-V de l'hôte
- **Exporter CSV** : Sauvegarde les résultats dans un fichier CSV UTF-8
- **Rafraîchir** : Relance une énumération complète

### Interprétation des alertes

| Alerte | Signification | Action recommandée |
|--------|---------------|-------------------|
| `[Secure Boot Off]` | Secure Boot désactivé sur la VM | Activer via paramètres de génération 2 |
| `[Pas de vTPM]` | Aucun TPM virtuel configuré | Ajouter vTPM pour Windows 11 VMs |
| `[Nombreux snapshots]` | Plus de 5 snapshots sur la VM | Fusionner les anciens snapshots |
| `[Non chiffré]` | Disque VHD non chiffré | Activer BitLocker dans la VM ou Shielded VM |


# 🚀 Vérifier installation

# 🚀 Installer Hyper-V (Server)

# 🚀 Ajouter au groupe

# 🚀 Se déconnecter et reconnecter pour appliquer l'appartenance

# 🚀 Vérifier les disques de la VM

# 🚀 Si pass-through, apparaîtra comme "Disque physique"

# 🚀 Vérifier génération

# 🚀 Activer Secure Boot (Gen2 uniquement)

## États des VMs

| Code | État | Description |
|------|------|-------------|
| 2 | En cours | VM en cours d'exécution |
| 3 | Arrêtée | VM éteinte |
| 4 | Sauvegardée | État sauvegardé sur disque |
| 6 | Sauvegarde | En cours de sauvegarde |
| 9 | Pause | VM en pause |
| 10 | Démarrage | VM en cours de démarrage |
| 32768 | Suspendue | VM suspendue |


## Environnement LAB-CONTROLLED

**AVERTISSEMENT** : Cet outil est destiné **uniquement** aux environnements de test, développement et audit interne.

### Limitations d'usage

- **Interdiction** : Auditer des hôtes Hyper-V sans autorisation écrite
- **Confidentialité** : Les rapports contiennent des informations sensibles (chemins, noms de VMs)
- **Sécurité** : Ne jamais désactiver Secure Boot/vTPM sans validation de l'équipe sécurité

### Configuration de test recommandée

#### Installation Hyper-V sur Windows 10/11

```powershell
Enable-WindowsOptionalFeature -Online -FeatureName Microsoft-Hyper-V -All

Restart-Computer
```

#### Création d'une VM de génération 2 avec vTPM

```powershell
New-VM -Name "TestVM" -Generation 2 -MemoryStartupBytes 4GB -NewVHDPath "C:\VMs\TestVM.vhdx" -NewVHDSizeBytes 60GB

Set-VMFirmware -VMName "TestVM" -EnableSecureBoot On

Set-VMKeyProtector -VMName "TestVM" -NewLocalKeyProtector
Enable-VMTPM -VMName "TestVM"

Get-VMSecurity -VMName "TestVM"
```

#### Créer des snapshots de test

```powershell
1..7 | ForEach-Object { Checkpoint-VM -Name "TestVM" -SnapshotName "Snapshot_$_" }

Get-VMSnapshot -VMName "TestVM"
```


## Fichiers de log

Emplacement :
```
%TEMP%\WinTools_HyperVIntrospector_log.txt
```

Format :
```
2025-01-15 13:15:30 - === Démarrage de HyperVIntrospector ===
2025-01-15 13:15:31 - WMI Hyper-V initialisé avec succès
2025-01-15 13:15:32 - Début de l'énumération des VMs
2025-01-15 13:15:33 - VM détectée: TestVM - État: En cours
2025-01-15 13:15:34 - VM détectée: DevVM - État: Arrêtée
2025-01-15 13:15:35 - Énumération terminée: 2 VM(s)
```


## Limitations techniques

1. **WMI Namespace** : Utilise `root\virtualization\v2` (Hyper-V Server 2012+). Les versions antérieures utilisaient `root\virtualization`.

2. **Chiffrement VHD** : La détection de BitLocker sur VHD nécessite le montage du disque. Cette version effectue une vérification de base via VirtDisk API.

3. **Shielded VMs** : Les VMs blindées (Shielded) ont des restrictions d'accès. Certaines propriétés peuvent être inaccessibles.

4. **Performance** : L'énumération peut être lente sur des hôtes avec de nombreuses VMs (> 50) et beaucoup de snapshots.

5. **Snapshots complexes** : L'outil compte les snapshots mais ne trace pas les chaînes parent-enfant complexes.


## 🔧 Dépannage

### Erreur "WMI Hyper-V non initialisé"

**Causes** :
- Hyper-V non installé
- Pas de privilèges administrateur
- Pas membre du groupe Hyper-V Administrators

**Solution** :
```powershell
Get-WindowsFeature -Name Hyper-V

Install-WindowsFeature -Name Hyper-V -IncludeManagementTools

Add-LocalGroupMember -Group "Hyper-V Administrators" -Member $env:USERNAME

```

### Erreur "Chemin VHD: N/A"

**Causes** :
- VM sans disque attaché
- Disque pass-through (disque physique)
- Permissions insuffisantes

**Solution** :
```powershell
Get-VMHardDiskDrive -VMName "TestVM"

```

### Secure Boot toujours "Non"

**Causes** :
- VM de génération 1 (pas de support UEFI)
- Secure Boot désactivé intentionnellement

**Solution** :
```powershell
Get-VM -Name "TestVM" | Select-Object Name, Generation

Set-VMFirmware -VMName "TestVM" -EnableSecureBoot On
```

### "Erreur lecture" pour chiffrement

**Causes** :
- Fichier VHD verrouillé (VM en cours)
- Format VHD non reconnu
- Permissions insuffisantes

**Solution** :
- Arrêter la VM avant vérification
- Vérifier que l'utilisateur a accès en lecture au chemin VHD


## 🔒 Sécurité et Éthique

### Utilisation responsable

- **Autorisation** : N'auditez que vos propres hôtes Hyper-V ou avec autorisation écrite
- **Confidentialité** : Les rapports peuvent révéler l'architecture virtuelle - protégez-les
- **Modifications** : Ne jamais modifier les paramètres de sécurité des VMs sans validation

### Bonnes pratiques Hyper-V

#### Sécurité des VMs

1. **VMs de génération 2** : Toujours privilégier Gen2 pour support Secure Boot/UEFI
2. **vTPM** : Activer sur toutes les VMs Windows 11 et pour BitLocker
3. **Secure Boot** : Activer sauf incompatibilité logicielle démontrée
4. **Shielded VMs** : Pour environnements multi-tenants sensibles

#### Gestion des snapshots

1. **Limiter le nombre** : Max 3-5 snapshots par VM
2. **Fusionner régulièrement** : Les snapshots dégradent les performances
3. **Pas de snapshots en production** : Utiliser des sauvegardes complètes

#### Chiffrement

1. **BitLocker dans VM** : Chiffrer le système d'exploitation invité
2. **Shielded VMs** : Pour données hautement sensibles
3. **Clés de récupération** : Toujours sauvegarder dans AD ou Azure AD


## Support

- **Email** : support@ayinedjimi-consultants.com
- **Documentation** :
  - [Hyper-V WMI](https://learn.microsoft.com/windows/win32/hyperv_v2/windows-virtualization-portal)
  - [Secure Boot sur VMs](https://learn.microsoft.com/windows-server/virtualization/hyper-v/learn-more/generation-2-virtual-machine-security-settings)
  - [Shielded VMs](https://learn.microsoft.com/windows-server/security/guarded-fabric-shielded-vm/guarded-fabric-and-shielded-vms)


## 📄 Licence

Copyright (c) 2025 Ayi NEDJIMI Consultants

Outil distribué à des fins éducatives et de recherche. Usage commercial soumis à licence.

- --

**Développé avec expertise par Ayi NEDJIMI Consultants**
*Virtualisation sécurisée et infrastructure Hyper-V*


- --

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>

- --

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>

- --

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>

- --

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>

---

<div align="center">

**⭐ Si ce projet vous plaît, n'oubliez pas de lui donner une étoile ! ⭐**

</div>