FROM ubuntu:22.04

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y \
    g++ \
    cmake \
    make \
    qtbase5-dev \
    libpq-dev \
    postgresql-client \
    fonts-dejavu-core \
    locales \
    xvfb \
    x11vnc \
    novnc \
    python3-websockify \
    x11-xkb-utils \
    openbox \
    && rm -rf /var/lib/apt/lists/*

# Генерация русской локали
RUN echo "ru_RU.UTF-8 UTF-8" > /etc/locale.gen && locale-gen
ENV LANG=ru_RU.UTF-8
ENV LANGUAGE=ru_RU:ru
ENV LC_ALL=ru_RU.UTF-8

WORKDIR /app
COPY . .

RUN mkdir -p build && cd build && cmake .. && cmake --build .

WORKDIR /app/build

# Запуск Xvfb, оконного менеджера, русской раскладки, VNC, noVNC и самого приложения
CMD ["sh", "-c", "Xvfb :99 -screen 0 1280x800x24 & sleep 2 && DISPLAY=:99 openbox & setxkbmap -display :99 ru & x11vnc -storepasswd \"${VNC_PASSWORD:-skud123}\" /tmp/vncpass && x11vnc -display :99 -forever -rfbauth /tmp/vncpass -shared -rfbport 5900 & websockify --web=/usr/share/novnc/ 6080 localhost:5900 & sleep 1 && DISPLAY=:99 exec ./skud_qt"]
