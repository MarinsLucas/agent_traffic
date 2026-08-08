extends Camera2D

# Configurações de sensibilidade
var zoom_factor: float = 1.1
var min_zoom: Vector2 = Vector2(0.2, 0.2) # O quão longe pode chegar
var max_zoom: Vector2 = Vector2(5.0, 5.0) # O quão perto pode chegar
var is_dragging: bool = false

func _ready():
	# Centraliza a câmera no meio dos nossos nós de teste iniciais
	position = Vector2(300, 250)

func _unhandled_input(event):
	# 1. Verifica os cliques do mouse
	if event is InputEventMouseButton:
		# Usamos o botão direito (ou do meio) para arrastar o mapa
		if event.button_index == MOUSE_BUTTON_RIGHT:
			is_dragging = event.pressed

		# Aplica o Zoom com a roda do mouse (Scroll)
		if event.pressed:
			if event.button_index == MOUSE_BUTTON_WHEEL_UP:
				zoom *= zoom_factor
			elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
				zoom /= zoom_factor
			
			# Limita o zoom para a tela não inverter ou afastar infinitamente
			zoom = zoom.clamp(min_zoom, max_zoom)

	# 2. Verifica o movimento do mouse enquanto arrasta
	if event is InputEventMouseMotion and is_dragging:
		# Movemos a posição da câmera na direção oposta ao mouse.
		# Dividir pelo zoom atual garante que arrastar pareça ter a mesma 
		# velocidade idependente da distância da câmera.
		position -= event.relative / zoom
