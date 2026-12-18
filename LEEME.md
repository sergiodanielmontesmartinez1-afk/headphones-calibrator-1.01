# Calibrador (VST3) — versión 0.1

Calibración de audífonos y simulación de ambientes de escucha. Ponlo como **último
plugin del canal master** (o en la sala de control) y **desactívalo antes de exportar**.

## 1. Crear el plugin para Windows (sin instalar programas)
1. Descomprime el ZIP.
2. En https://github.com crea una cuenta y un repositorio nuevo (puede ser privado).
3. En el repositorio: **Add file > Upload files**, arrastra **el contenido** de la carpeta
   `calibrador` (incluida `.github`) y pulsa **Commit changes**.
4. Abre la pestaña **Actions** y espera a que termine "Compilar VST3".
5. Entra a esa ejecución y descarga **Calibrador-windows** (sección *Artifacts*).
   El de Mac no lo necesitas. Si `.github` no se subió, no aparecerá nada en Actions.

## 2. Instalar en LUNA
1. Descomprime la descarga y copia la carpeta `Calibrador.vst3` a
   `C:\Program Files\Common Files\VST3\`
2. Reinicia LUNA e inserta **Calibrador** como último plugin de la salida de monitoreo/master.
3. **Desactívalo antes de exportar (bounce).**

## 3. Cargar el perfil de tus DT 990 Pro X
En el plugin pulsa **Cargar perfil de audífonos** y elige
`perfiles\Beyerdynamic DT 990 Pro X ParametricEQ.txt`. Luego usa **Guardar preset**.
Créditos y licencia del perfil en `perfiles\CREDITOS.txt`.

## Controles
- **Intensidad de corrección**: 0 % a 100 % de la curva del perfil.
- **Ambiente**: monitores de 5", 8" y grandes, estudio de mezcla, mastering, automóvil,
  laptop, teléfono y club. **Intensidad del ambiente** regula cuánto se aplica.
- **Mono**: suma (L+R)/2.
- **Guardar / Abrir preset**: archivo `.calpreset` con todos los ajustes y el perfil incluido.
  El DAW además guarda el estado dentro de tu proyecto.

## Limitaciones
- Los ambientes son **aproximaciones diseñadas a mano** (EQ, cruce entre canales,
  reflexiones y reverberación corta). No son mediciones de salas ni de autos reales,
  así que no suenan igual que Realphones o SoundID.
- Solo estéreo.
- Sin limitador: con realces grandes revisa que la salida no sature.

## Licencia
Usa JUCE, que tiene licencia doble (AGPLv3 o comercial). Para uso personal no hay problema;
si vas a distribuirlo o venderlo, revisa los términos en https://juce.com.

## Verificado
Compilado y probado en Linux (pruebas de audio y carga en un host VST3).
**Aún no se ha compilado ni probado en Windows o Mac, ni en un DAW comercial.**
