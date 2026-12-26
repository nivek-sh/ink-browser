# Desarrollar Punku en Windows

Todo lo propio de Punku vive en esta carpeta, en `patches/punku/` y en `chromium/`. El resto es
Helium y no se edita. El plan completo está en [PLAN.md](PLAN.md).

## Preparar una máquina

Hace falta Windows 11, Git, 7-Zip o NanaZip, y al menos 100 GB libres (lo que pide Chromium).

```powershell
git clone -c core.autocrlf=false -b punku https://github.com/nivek-sh/punku-browser.git
cd punku-browser
git remote add upstream https://github.com/imputnet/helium.git

# Como administrador: Modo Desarrollador, Visual Studio Build Tools 2026 y SDK
.\punku\setup-admin.ps1

# Sin permisos especiales: descarga Chromium y aplica los parches
.\punku\punku.ps1 setup
```

`core.autocrlf=false` es obligatorio: con finales de línea de Windows, los parches no aplican.

## Día a día

```powershell
.\punku\punku.ps1 build     # compila
.\punku\punku.ps1 run       # abre Punku con un perfil de desarrollo aparte
.\punku\punku.ps1 status    # en qué versión de Helium estamos y cuál es la última
.\punku\punku.ps1           # lista todos los comandos
```

Todo lo descargado y compilado queda en `build/`, que git ignora.

La primera compilación tarda horas; las siguientes solo rehacen lo que cambia. Con 32 GB de RAM,
12 hilos (`build -j 12`) caben si no hay otro trabajo pesado abierto; si la memoria se agota, basta
con repetir el comando con menos y sigue donde estaba. Excluir `build/` de Windows Defender
acelera bastante.

## Crear un parche

Los parches se editan sobre el código ya parcheado de `build/src`, con `q` (compatible con quilt):

```powershell
.\punku\punku.ps1 q pop helium/windows/updater/update-notifications.patch  # último del core
.\punku\punku.ps1 q new punku/mi-funcion.patch
.\punku\punku.ps1 q add chrome/browser/ui/browser.cc                        # antes de editarlo
# ...editar...
.\punku\punku.ps1 q refresh
.\punku\punku.ps1 push                                                      # el resto encima
```

Cuando ya exista algún parche de Punku, el primer `q pop` va al último de ellos. Un parche creado
después de los de `helium-windows` acabaría en su checkout en vez de en este repo.

Los archivos nuevos no van en parches: se crean en `build/src` y se registran con
`.\punku\punku.ps1 add <ruta>`, que los mueve a `chromium/`.

Para eliminar un parche, `q delete -r` y borrar también su archivo de `patches/punku/`.

Antes de hacer commit, `.\punku\punku.ps1 unmerge` devuelve los parches a `patches/`. Para seguir
trabajando, `.\punku\punku.ps1 merge`.

## Nombre y logo

- **Nombre.** `chromium/tools/grit/grit/punku_name.py` cambia «Chromium» y «Helium» por «Punku»
  al empaquetar los textos, en todos los idiomas y sin tocar las traducciones. Conserva «Helium»
  donde se habla de sus servidores y de sus socios, porque no son nuestros.
- **Logo.** Los originales son los SVG de `punku/branding/`. `punku/branding.py` dibuja con ellos
  los iconos de todos los tamaños y los pone donde Helium pone los suyos. Tras cambiar un SVG,
  `.\punku\punku.ps1 resources` y volver a compilar. Los SVG solo pueden tener `rect` y `path`, con
  coordenadas absolutas. Un hueco es un contorno dentro de otro, trazado en sentido contrario.
- **Identidad en Windows.** `patches/punku/identity.patch`: carpetas, registro e identificadores.

## Servidores de Helium

Punku no los usa. Sus direcciones están cambiadas en `chromium/components/helium_services/` por una
que Chromium bloquea antes de conectar, y `patches/punku/no-services.patch` apaga las funciones que
dependen de ellos. Antes de compilar, `check_servers` en `punku/punku.py` busca direcciones de
Helium y se para si aparece una que no conoce. Entonces hay que ver qué hace: si conecta, se quita;
si no, se añade a `HELIUM_ADDRESSES` con el motivo.

Las extensiones se instalan y se actualizan directamente desde Google. `patches/punku/webstore.patch`
añade la versión que Google exige y quita las cookies, para que no sepa de qué cuenta son.

## Actualizar a la última versión de Helium

Cada día, `.github/workflows/punku-upstream.yml` mira si hay una versión nueva. Si la hay, prueba el
rebase y todos los parches con `punku/check_release.py`, y abre un issue: o está lista para
actualizar, o dice en qué commit choca o qué parches no aplican. No compila ni cambia nada. Si el
repositorio tiene los issues apagados, lo que falla es la propia acción, y GitHub avisa por correo.

De las acciones de Helium solo está activa «Check patch series correctness». Las demás publicarían
versiones suyas aquí o descargarían Chromium entero con cada push, y están desactivadas en la
pestaña Actions.

```powershell
.\punku\punku.ps1 pop
.\punku\punku.ps1 unmerge
.\punku\punku.ps1 sync
.\punku\punku.ps1 reset
.\punku\punku.ps1 setup
```

Si hay conflictos, se resuelven como en cualquier rebase, se termina con `git rebase --continue` y
se repite `sync`. El estado anterior queda en el tag `punku-before-<versión>`.
