extends TrafficSimulator

func _ready():
	RenderingServer.set_default_clear_color(Color("#f2f0e6"))
	carregar_mapa("res://mapa_inicial.txt")
	popular_malha(3)

# Essa função roda a cada frame (60x por segundo) atrelada ao delta do C++
func _process(delta):
	# 1. Avança a lógica do motor C++
	for i in range(1):
		atualizar_simulacao(delta)

	# 2. Pede para a GPU desenhar o novo estado
	queue_redraw()
	

func _draw():
	# Paleta de Cores
	var cor_rua = Color("#323232")
	var cor_no = Color("#7c8c50")
	var cor_carro = Color("#e05a3d") # Laranja avermelhado vibrante
	
	var espessura_rua = 8.0
	var raio_no = 12.0
	var tamanho_carro = 6.0

	# 1. Desenhar as Ruas
	var linhas = get_ruas_linhas()
	if linhas.size() > 0:
		for i in range(0, linhas.size(), 2):
			var ponto_a = linhas[i]
			var ponto_b = linhas[i+1]
			draw_line(ponto_a, ponto_b, cor_rua, espessura_rua, true)

	# 2. Desenhar os Cruzamentos
	var posicoes_conexoes = get_conexoes_posicoes()
	for pos in posicoes_conexoes:
		draw_circle(pos, raio_no, cor_no)
		
	# 3. Desenhar a Frota de Carros
	var posicoes_carros = get_agentes_posicoes()
	for pos in posicoes_carros:
		# Desenha bolinhas laranjas para representar os agentes
		draw_circle(pos, tamanho_carro, cor_carro)
