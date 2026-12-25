# Desarrollar Ink en Windows

Todo lo propio de Ink vive en esta carpeta, en `patches/ink/` y en `chromium/`. El resto es Helium
y no se edita. El plan completo está en [PLAN.md](PLAN.md).

## Preparar una máquina

Hace falta Windows 11, Git, 7-Zip o NanaZip, y al menos 100 GB libres (lo que pide Chromium).

```powershell
git clone -c core.autocrlf=false -b ink https://github.com/nivek-sh/ink-browser.git
cd ink-browser
git remote add upstream https://github.com/imputnet/helium.git

# Como administrador: Modo Desarrollador, Visual Studio Build Tools 2026 y SDK
.\ink\setup-admin.ps1

# Sin permisos especiales: descarga Chromium y aplica los parches
.\ink\ink.ps1 setup
```

`core.autocrlf=false` es obligatorio: con finales de línea de Windows, los parches no aplican.

## Día a día

```powershell
.\ink\ink.ps1 build     # compila
.\ink\ink.ps1 run       # abre Ink con un perfil de desarrollo aparte
.\ink\ink.ps1 status    # en qué versión de Helium estamos y cuál es la última
.\ink\ink.ps1           # lista todos los comandos
```

Todo lo descargado y compilado queda en `build/`, que git ignora.

La primera compilación tarda horas; las siguientes solo rehacen lo que cambia. Con 32 GB de RAM,
12 hilos (`build -j 12`) caben si no hay otro trabajo pesado abierto; si la memoria se agota, basta
con repetir el comando con menos y sigue donde estaba. Excluir `build/` de Windows Defender
acelera bastante.

## Crear un parche

Los parches se editan sobre el código ya parcheado de `build/src`, con `q` (compatible con quilt):

```powershell
.\ink\ink.ps1 q pop helium/windows/updater/update-notifications.patch   # último parche del core
.\ink\ink.ps1 q new ink/mi-funcion.patch
.\ink\ink.ps1 q add chrome/browser/ui/browser.cc                        # antes de editarlo
# ...editar...
.\ink\ink.ps1 q refresh
.\ink\ink.ps1 push                                                      # el resto encima
```

Cuando ya exista algún parche de Ink, el primer `q pop` va al último de ellos. Un parche creado
después de los de `helium-windows` acabaría en su checkout en vez de en este repo.

Los archivos nuevos no van en parches: se crean en `build/src` y se registran con
`.\ink\ink.ps1 add <ruta>`, que los mueve a `chromium/`.

Para eliminar un parche, `q delete -r` y borrar también su archivo de `patches/ink/`.

Antes de hacer commit, `.\ink\ink.ps1 unmerge` devuelve los parches a `patches/`. Para seguir
trabajando, `.\ink\ink.ps1 merge`.

## Nombre y logo

- **Nombre.** `chromium/tools/grit/grit/ink_name.py` cambia «Chromium» y «Helium» por «Ink» al
  empaquetar los textos, en todos los idiomas y sin tocar las traducciones. Conserva «Helium» donde
  se habla de sus servidores y de sus socios, porque no son nuestros.
- **Logo.** Los originales son los SVG de `ink/branding/`. `ink/branding.py` dibuja con ellos los
  iconos de todos los tamaños y los pone donde Helium pone los suyos. Tras cambiar un SVG,
  `.\ink\ink.ps1 resources` y volver a compilar. Los SVG solo pueden tener `rect` y `path`, con
  coordenadas absolutas.
- **Identidad en Windows.** `patches/ink/identity.patch`: carpetas, registro e identificadores.

## Servidores de Helium

Ink no los usa. Sus direcciones están cambiadas en `chromium/components/helium_services/` por una que
Chromium bloquea antes de conectar, y `patches/ink/no-services.patch` apaga las funciones que
dependen de ellos. Antes de compilar, `check_servers` en `ink/ink.py` busca direcciones de Helium y se
para si aparece una que no conoce. Entonces hay que ver qué hace: si conecta, se quita; si no, se
añade a `HELIUM_ADDRESSES` con el motivo.

## Actualizar a la última versión de Helium

```powershell
.\ink\ink.ps1 pop
.\ink\ink.ps1 unmerge
.\ink\ink.ps1 sync
.\ink\ink.ps1 reset
.\ink\ink.ps1 setup
```

Si hay conflictos, se resuelven como en cualquier rebase, se termina con `git rebase --continue` y
se repite `sync`. El estado anterior queda en el tag `ink-before-<versión>`.
