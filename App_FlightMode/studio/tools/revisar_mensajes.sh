#!/usr/bin/env bash
# Revisión estática de compatibilidad de mensajes PX4 <-> ROS 2 (sólo lectura).
#
#   ./revisar_mensajes.sh [paquete] [workspace]
#   ./revisar_mensajes.sh step_test_mode ~/ros2_ws
#
# 1. Rama/commit de px4_msgs (debe corresponder a la versión del firmware).
# 2. Para cada tópico /fmu/* que aparece en el código del paquete:
#    - lee MESSAGE_VERSION del .msg correspondiente;
#    - si es > 0, PX4 lo publica como <tópico>_vN. Está bien si el código resuelve la
#      versión (px4Topic<T>(...) o getMessageNameVersion<T>() en esa línea o las 2 anteriores,
#      o usa los helpers px4_ros2::Odometry*/VehicleStatus); si no, se marca como error.
# La comprobación en vivo (publicadores reales) está en FlightMode Studio → Diagnóstico.
set -u
PKG=${1:-step_test_mode}
WS=${2:-$HOME/ros2_ws}
MSGDIR=$WS/src/px4_msgs/msg
SRC=$WS/src/$PKG
[ -d "$SRC" ] || { echo "No existe $SRC"; exit 1; }

echo "== px4_msgs: rama $(git -C "$WS/src/px4_msgs" branch --show-current 2>/dev/null)," \
     "commit $(git -C "$WS/src/px4_msgs" log -1 --format='%h %ad' --date=short 2>/dev/null)"
echo "== Tópicos /fmu en $PKG"

errores=0
# awk: imprime "tópico|1" si la línea o las 2 anteriores contienen un resolvedor de versión
while IFS='|' read -r t resuelto; do
  name=${t##*/}
  msg=$(echo "$name" | sed -E 's/(^|_)([a-z])/\U\2/g')
  f=$MSGDIR/$msg.msg
  if [ ! -f "$f" ]; then printf "  ?  %-40s (no encontré %s.msg)\n" "$t" "$msg"; continue; fi
  v=$(grep -oP 'MESSAGE_VERSION = \K\d+' "$f" || echo 0)
  if [ "$v" -eq 0 ]; then
    printf "  ✓  %-40s v0, sin sufijo\n" "$t"
  elif [ "$resuelto" = 1 ]; then
    printf "  ✓  %-40s v%s, el código agrega _v%s\n" "$t" "$v" "$v"
  else
    printf "  ✗  %-40s v%s: PX4 publica %s_v%s y el código usa el nombre sin sufijo\n" "$t" "$v" "$t" "$v"
    errores=$((errores + 1))
  fi
done < <(find "$SRC/src" "$SRC/include" -name '*.[ch]pp' -print0 2>/dev/null | xargs -0 awk '
  { w2 = w1; w1 = prev; prev = $0
    ctx = w2 "\n" w1 "\n" $0
    while (match($0, /"\/?fmu\/(out|in)\/[a-z_0-9]+"/)) {
      t = substr($0, RSTART + 1, RLENGTH - 2)
      r = (ctx ~ /px4Topic[ \t]*</ || ctx ~ /getMessageNameVersion/) ? 1 : 0
      print t "|" r
      $0 = substr($0, RSTART + RLENGTH)
    }
  }' | sort -u)

helpers=$(grep -rhoE 'px4_ros2::(Odometry[A-Za-z]+|VehicleStatus)' "$SRC/src" "$SRC/include" 2>/dev/null | sort -u | tr '\n' ' ')
[ -n "$helpers" ] && echo "  (helpers de la librería, versionados automáticamente: $helpers)"

# 3. ¿El firmware publica esos tópicos? (sólo si está el código fuente de PX4 en esta máquina)
DDS=${PX4_DIR:-$HOME/PX4-Autopilot}/src/modules/uxrce_dds_client/dds_topics.yaml
if [ -f "$DDS" ]; then
  echo "== Tópicos /fmu/out publicados por el firmware ($DDS)"
  pub=$(awk '/^publications:/{p=1;next} /^[a-z_]+:/{p=0} p && /^[ \t]*- topic:/{print $3}' "$DDS" | sed 's#^/fmu/out/##')
  for base in $(grep -rhoE '"/?fmu/out/[a-z_0-9]+"' "$SRC/src" "$SRC/include" | tr -d '"' | sed -E 's#^/?fmu/out/##; s/_v[0-9]+$//' | sort -u); do
    if echo "$pub" | grep -qx "$base"; then
      printf "  ✓  %s\n" "$base"
    else
      printf "  ✗  %-32s NO está en publications: de dds_topics.yaml (nunca llegará a ROS 2)\n" "$base"
      errores=$((errores + 1))
    fi
  done
else
  echo "== (sin código fuente de PX4 aquí: el check de dds_topics.yaml se omite; en hardware usa el check en vivo)"
fi
echo
if [ "$errores" -eq 0 ]; then echo "Resultado: sin tópicos desactualizados."; else echo "Resultado: $errores problema(s): tópicos sin sufijo de versión o no publicados por el firmware."; fi
exit "$errores"
